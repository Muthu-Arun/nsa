#include "mission/mission_analyzer.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <format>
#include <numeric>
#include <ranges>

namespace lunar::mission {

SiteMissionSummary MissionAnalyzer::analyze_site(
    const terrain::LandingSite& site,
    const MissionConfig& config
) {
    SiteMissionSummary summary{};
    summary.site_id = site.id;
    summary.site_name = site.name;
    summary.region_category = site.region_category;
    summary.lat_deg = site.coord.lat_deg;
    summary.lon_deg = site.coord.lon_deg;
    summary.alt_m = site.coord.alt_m;
    summary.mast_height_m = site.mast_height_m;

    const double step_days = std::max(0.01, config.time_step_hours / 24.0);
    const int num_steps = std::max(2, static_cast<int>(std::ceil(config.duration_days / step_days)) + 1);
    summary.timeline.reserve(static_cast<std::size_t>(num_steps));

    astro::SelenographicCoord observer_coord = site.coord;
    observer_coord.alt_m += site.mast_height_m;

    int lit_count = 0;
    int full_lit_count = 0;
    int comm_count = 0;
    int joint_count = 0;

    double sum_flux = 0.0;
    double sum_power = 0.0;
    double peak_power = 0.0;
    double total_energy_kwh = 0.0;

    double current_dark_hours = 0.0;
    double max_dark_hours = 0.0;

    double current_blackout_hours = 0.0;
    double max_blackout_hours = 0.0;

    double current_joint_start_jd = config.start_jd;
    double current_joint_hours = 0.0;
    WindowSpan best_joint{};

    double battery_kwh = config.battery_capacity_kwh;
    double min_soc_pct = 100.0;

    for (int i = 0; i < num_steps; ++i) {
        const double elapsed_days = std::min(config.duration_days, static_cast<double>(i) * step_days);
        const double jd = config.start_jd + elapsed_days;

        const astro::EphemerisState eph = astro::EphemerisEngine::compute_state(jd, observer_coord);

        const double sun_hz_el = site.horizon.elevation_at_azimuth(eph.sun_horizon.azimuth_deg);
        const double earth_hz_el = site.horizon.elevation_at_azimuth(eph.earth_horizon.azimuth_deg);

        const double sun_clearance = eph.sun_horizon.elevation_deg - sun_hz_el;
        const double earth_clearance = eph.earth_horizon.elevation_deg - earth_hz_el;

        const double solar_frac = astro::EphemerisEngine::compute_solar_disk_fraction(
            eph.sun_horizon.elevation_deg, sun_hz_el, eph.sun_distance_au
        );
        const double earth_frac = astro::EphemerisEngine::compute_earth_disk_fraction(
            eph.earth_horizon.elevation_deg, earth_hz_el
        );

        // Solar irradiance adjusted for Sun-Moon distance (1/r^2)
        const double toa_flux = astro::kSolarConstantWm2 / (eph.sun_distance_au * eph.sun_distance_au);
        const double sun_el_rad = eph.sun_horizon.elevation_deg * astro::kDegToRad;

        double incidence_factor = 0.0;
        switch (config.array_mode) {
            case SolarArrayMode::TwoAxisVerticalMast:
                // 2-axis sun-tracking mast array maintains normal incidence to sun rays
                incidence_factor = 1.0;
                break;
            case SolarArrayMode::CylindricalMast:
                // Vertical cylinder effective cross-section = (1/pi) * cos(el)
                incidence_factor = std::max(0.0, std::cos(sun_el_rad)) * 0.6366;
                break;
            case SolarArrayMode::HorizontalDeck:
                // Horizontal deck proportional to sin(el) — very low at South Pole!
                incidence_factor = std::max(0.0, std::sin(sun_el_rad));
                break;
        }

        const double effective_flux_wm2 = toa_flux * solar_frac * incidence_factor;
        const double electric_power_kw =
            (effective_flux_wm2 * config.solar_array_area_m2 * config.solar_efficiency) * 1e-3;

        // Update battery state-of-charge over time_step_hours
        if (i > 0) {
            const double net_power_kw = electric_power_kw - config.housekeeping_load_kw;
            battery_kwh = std::clamp(
                battery_kwh + net_power_kw * config.time_step_hours,
                0.0,
                std::max(0.1, config.battery_capacity_kwh)
            );
            total_energy_kwh += electric_power_kw * config.time_step_hours;
        }
        const double soc_pct = (config.battery_capacity_kwh > 0.0)
                             ? (100.0 * battery_kwh / config.battery_capacity_kwh)
                             : 0.0;
        min_soc_pct = std::min(min_soc_pct, soc_pct);
        if (soc_pct <= 0.01) {
            summary.battery_depleted = true;
        }

        const bool is_sun_lit = (solar_frac >= 0.10);
        const bool is_full_lit = (solar_frac >= 0.95);
        const bool is_dte_active = (earth_clearance >= config.min_dte_clearance_deg);
        const bool is_joint = is_sun_lit && is_dte_active;

        if (is_sun_lit) {
            ++lit_count;
            current_dark_hours = 0.0;
        } else {
            current_dark_hours += config.time_step_hours;
            max_dark_hours = std::max(max_dark_hours, current_dark_hours);
        }

        if (is_full_lit) ++full_lit_count;

        if (is_dte_active) {
            ++comm_count;
            current_blackout_hours = 0.0;
        } else {
            current_blackout_hours += config.time_step_hours;
            max_blackout_hours = std::max(max_blackout_hours, current_blackout_hours);
        }

        if (is_joint) {
            if (current_joint_hours == 0.0) {
                current_joint_start_jd = jd;
            }
            ++joint_count;
            current_joint_hours += config.time_step_hours;
            if (current_joint_hours > best_joint.duration_hours) {
                best_joint.start_jd = current_joint_start_jd;
                best_joint.end_jd = jd;
                best_joint.duration_hours = current_joint_hours;
            }
        } else {
            current_joint_hours = 0.0;
        }

        sum_flux += effective_flux_wm2;
        sum_power += electric_power_kw;
        peak_power = std::max(peak_power, electric_power_kw);

        summary.timeline.push_back(TimeStepRecord{
            .julian_date = jd,
            .elapsed_days = elapsed_days,
            .sun_az_deg = eph.sun_horizon.azimuth_deg,
            .sun_el_deg = eph.sun_horizon.elevation_deg,
            .sun_horizon_el_deg = sun_hz_el,
            .sun_clearance_deg = sun_clearance,
            .solar_disk_fraction = solar_frac,
            .solar_flux_wm2 = effective_flux_wm2,
            .electric_power_kw = electric_power_kw,
            .battery_soc_pct = soc_pct,
            .earth_az_deg = eph.earth_horizon.azimuth_deg,
            .earth_el_deg = eph.earth_horizon.elevation_deg,
            .earth_horizon_el_deg = earth_hz_el,
            .earth_clearance_deg = earth_clearance,
            .earth_disk_fraction = earth_frac,
            .dte_comm_active = is_dte_active,
            .dte_fspl_xband_db = eph.dte_fspl_xband_db,
            .sun_illuminated = is_sun_lit,
            .joint_ops_active = is_joint
        });
    }

    const double inv_n = 1.0 / static_cast<double>(num_steps);
    summary.sunlight_pct = 100.0 * static_cast<double>(lit_count) * inv_n;
    summary.full_sunlight_pct = 100.0 * static_cast<double>(full_lit_count) * inv_n;
    summary.dte_comm_pct = 100.0 * static_cast<double>(comm_count) * inv_n;
    summary.joint_ops_pct = 100.0 * static_cast<double>(joint_count) * inv_n;

    summary.mean_solar_flux_wm2 = sum_flux * inv_n;
    summary.mean_electric_power_kw = sum_power * inv_n;
    summary.peak_electric_power_kw = peak_power;
    summary.total_energy_generated_kwh = total_energy_kwh;
    summary.max_continuous_darkness_hours = max_dark_hours;
    summary.min_battery_soc_pct = min_soc_pct;
    summary.max_comm_blackout_hours = max_blackout_hours;
    summary.best_joint_window = best_joint;

    // Darkness survival sub-score: 100 if 0 hrs darkness, decays smoothly over 150 hours
    const double survival_score = 100.0 * std::exp(-max_dark_hours / 120.0);
    const double w_sum = std::max(0.001, config.weight_solar + config.weight_dte_comm + config.weight_darkness_survival);
    summary.composite_score = (
        config.weight_solar * summary.sunlight_pct +
        config.weight_dte_comm * summary.dte_comm_pct +
        config.weight_darkness_survival * survival_score
    ) / w_sum;

    return summary;
}

std::vector<SiteMissionSummary> MissionAnalyzer::analyze_all_sites(
    const std::vector<terrain::LandingSite>& sites,
    const MissionConfig& config
) {
    std::vector<SiteMissionSummary> results;
    results.reserve(sites.size());
    for (const auto& site : sites) {
        results.push_back(analyze_site(site, config));
    }
    return results;
}

std::vector<DateWindowCandidate> MissionAnalyzer::sweep_annual_windows(
    const terrain::LandingSite& site,
    const MissionConfig& base_config,
    int num_windows
) {
    std::vector<DateWindowCandidate> candidates;
    candidates.reserve(static_cast<std::size_t>(num_windows));

    MissionConfig cfg = base_config;
    cfg.duration_days = 29.53059; // 1 synodic lunar cycle per window
    cfg.time_step_hours = 4.0;    // Fast 4-hour step for 12-month sweep

    for (int w = 0; w < num_windows; ++w) {
        cfg.start_jd = base_config.start_jd + static_cast<double>(w) * 29.53059;
        const auto start_utc = astro::UtcDateTime::from_julian_date(cfg.start_jd);
        const SiteMissionSummary s = analyze_site(site, cfg);

        candidates.push_back(DateWindowCandidate{
            .label = std::format("Cycle {:02d} ({})", w + 1, start_utc.to_compact_date()),
            .start_utc = start_utc,
            .duration_days = cfg.duration_days,
            .sunlight_pct = s.sunlight_pct,
            .dte_comm_pct = s.dte_comm_pct,
            .joint_ops_pct = s.joint_ops_pct,
            .max_darkness_hours = s.max_continuous_darkness_hours,
            .composite_score = s.composite_score
        });
    }

    return candidates;
}

std::expected<void, std::string> MissionAnalyzer::export_comparison_csv(
    const std::vector<SiteMissionSummary>& summaries,
    const MissionConfig& config,
    std::string_view filepath
) {
    std::ofstream out{std::string(filepath)};
    if (!out.is_open()) {
        return std::unexpected(std::format("Could not open '{}' for writing", filepath));
    }

    const auto start_utc = astro::UtcDateTime::from_julian_date(config.start_jd);
    out << std::format("# Artemis Lunar South Pole Mission Trade-Study Comparison\n");
    out << std::format("# Start Epoch: {} | Duration: {:.2f} days | Step: {:.2f} hrs\n",
                       start_utc.to_iso_string(), config.duration_days, config.time_step_hours);
    out << "site_id,site_name,category,lat_deg,lon_deg,alt_m,mast_m,"
           "sunlight_pct,dte_comm_pct,joint_ops_pct,mean_flux_wm2,mean_power_kw,"
           "max_darkness_hrs,min_battery_soc_pct,max_comm_blackout_hrs,best_joint_window_hrs,composite_score\n";

    for (const auto& s : summaries) {
        out << std::format(
            "{},\"{}\",\"{}\",{:.4f},{:.4f},{:.1f},{:.1f},"
            "{:.2f},{:.2f},{:.2f},{:.1f},{:.3f},"
            "{:.1f},{:.1f},{:.1f},{:.1f},{:.2f}\n",
            s.site_id, s.site_name, s.region_category, s.lat_deg, s.lon_deg, s.alt_m, s.mast_height_m,
            s.sunlight_pct, s.dte_comm_pct, s.joint_ops_pct, s.mean_solar_flux_wm2, s.mean_electric_power_kw,
            s.max_continuous_darkness_hours, s.min_battery_soc_pct, s.max_comm_blackout_hours,
            s.best_joint_window.duration_hours, s.composite_score
        );
    }
    return {};
}

std::expected<void, std::string> MissionAnalyzer::export_site_timeline_csv(
    const SiteMissionSummary& summary,
    std::string_view filepath
) {
    std::ofstream out{std::string(filepath)};
    if (!out.is_open()) {
        return std::unexpected(std::format("Could not open '{}' for writing", filepath));
    }

    out << std::format("# Lunar South Pole Site Ephemeris & Power/Comm Timeline: {}\n", summary.site_name);
    out << "utc_timestamp,julian_date,elapsed_days,"
           "sun_az_deg,sun_el_deg,sun_horizon_el_deg,sun_clearance_deg,solar_disk_fraction,"
           "solar_flux_wm2,electric_power_kw,battery_soc_pct,"
           "earth_az_deg,earth_el_deg,earth_horizon_el_deg,earth_clearance_deg,dte_comm_active,joint_ops_active\n";

    for (const auto& r : summary.timeline) {
        const auto utc = astro::UtcDateTime::from_julian_date(r.julian_date);
        out << std::format(
            "\"{}\",{:.5f},{:.4f},"
            "{:.3f},{:.4f},{:.4f},{:.4f},{:.4f},"
            "{:.2f},{:.3f},{:.2f},"
            "{:.3f},{:.4f},{:.4f},{:.4f},{},{}\n",
            utc.to_iso_string(), r.julian_date, r.elapsed_days,
            r.sun_az_deg, r.sun_el_deg, r.sun_horizon_el_deg, r.sun_clearance_deg, r.solar_disk_fraction,
            r.solar_flux_wm2, r.electric_power_kw, r.battery_soc_pct,
            r.earth_az_deg, r.earth_el_deg, r.earth_horizon_el_deg, r.earth_clearance_deg,
            r.dte_comm_active ? 1 : 0, r.joint_ops_active ? 1 : 0
        );
    }
    return {};
}

std::expected<void, std::string> MissionAnalyzer::export_mission_report_markdown(
    const std::vector<SiteMissionSummary>& summaries,
    const MissionConfig& config,
    std::string_view filepath
) {
    std::ofstream out{std::string(filepath)};
    if (!out.is_open()) {
        return std::unexpected(std::format("Could not open '{}' for writing", filepath));
    }

    const auto start_utc = astro::UtcDateTime::from_julian_date(config.start_jd);
    const auto end_utc = astro::UtcDateTime::from_julian_date(config.start_jd + config.duration_days);

    out << "# Artemis Lunar South Pole Mission Planning Trade-Study Report\n\n";
    out << std::format("- **Analysis Epoch Window:** `{}` to `{}` ({:.2f} Earth days)\n",
                       start_utc.to_iso_string(), end_utc.to_iso_string(), config.duration_days);
    out << std::format("- **Solar Array Configuration:** `{:.1f} m²` Area, `{:.0f}%` Efficiency, `{:.2f} kW` Base Load, `{:.1f} kWh` Battery\n",
                       config.solar_array_area_m2, config.solar_efficiency * 100.0,
                       config.housekeeping_load_kw, config.battery_capacity_kwh);
    out << std::format("- **DTE Communication Clearance Mask:** `+{:.2f}°` above local terrain horizon\n\n",
                       config.min_dte_clearance_deg);

    out << "## Multi-Site Comparison Matrix\n\n";
    out << "| Landing Site | Lat / Lon | Elev (m) | Sunlight % | DTE Comm % | Joint Ops % | Mean Power (kW) | Max Darkness (hrs) | Min Battery SoC % | Score |\n";
    out << "| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |\n";

    std::vector<const SiteMissionSummary*> sorted;
    for (const auto& s : summaries) sorted.push_back(&s);
    std::ranges::sort(sorted, [](const auto* a, const auto* b) {
        return a->composite_score > b->composite_score;
    });

    for (const auto* s : sorted) {
        out << std::format(
            "| **{}** | `{:.2f}°, {:.1f}°` | `{:.0f}` | `{:.1f}%` | `{:.1f}%` | **`{:.1f}%`** | `{:.2f}` | `{:.1f}` | `{:.1f}%` | **`{:.1f}`** |\n",
            s->site_name, s->lat_deg, s->lon_deg, s->alt_m,
            s->sunlight_pct, s->dte_comm_pct, s->joint_ops_pct,
            s->mean_electric_power_kw, s->max_continuous_darkness_hours,
            s->min_battery_soc_pct, s->composite_score
        );
    }

    if (!sorted.empty()) {
        const auto* top = sorted.front();
        const auto gw_start = astro::UtcDateTime::from_julian_date(top->best_joint_window.start_jd);
        const auto gw_end = astro::UtcDateTime::from_julian_date(top->best_joint_window.end_jd);
        out << "\n## Recommended Primary Site & Golden Window\n\n";
        out << std::format("- **Top Ranked Site:** **{}** (Composite Score: `{:.1f}/100`)\n",
                           top->site_name, top->composite_score);
        out << std::format("- **Longest Continuous Joint Operations Window (Sun + DTE):** `{:.1f} hours` (`{}` to `{}`)\n",
                           top->best_joint_window.duration_hours, gw_start.to_iso_string(), gw_end.to_iso_string());
    }

    return {};
}

TraverseAnalysisResult MissionAnalyzer::analyze_traverse(
    const terrain::SouthPoleDEM& dem,
    const std::vector<TraverseWaypoint>& waypoints,
    const TraverseConfig& config
) {
    TraverseAnalysisResult res{};
    if (waypoints.empty()) {
        res.verdict_summary = "No waypoints defined.";
        return res;
    }

    const double base_x_km = waypoints.front().x_km;
    const double base_y_km = waypoints.front().y_km;
    const double speed_kmh = std::max(0.1, config.rover_speed_kmh);
    const double speed_ms = speed_kmh / 3.6;
    constexpr double kLunarGravityMs2 = 1.625;

    double cum_dist_km = 0.0;
    double cum_hours = 0.0;
    double battery_kwh = config.rover_battery_kwh;

    int lit_count = 0;
    int dte_count = 0;
    int relay_count = 0;
    int comm_count = 0;

    auto evaluate_point = [&](int wp_idx, bool is_stop, double x_km, double y_km, double dt_hours, double grade_rad) {
        const double jd = config.start_jd + (cum_hours / 24.0);
        const auto [lat_deg, lon_deg] = terrain::SouthPoleDEM::xy_km_to_latlon(x_km, y_km);
        const double elev_m = dem.sample_elevation_m(x_km, y_km);
        const auto norm = dem.sample_normal(x_km, y_km);
        const double slope_deg = std::acos(std::clamp(static_cast<double>(norm[2]), -1.0, 1.0)) * astro::kRadToDeg;

        astro::SelenographicCoord obs_coord{
            .lat_deg = lat_deg,
            .lon_deg = lon_deg,
            .alt_m = elev_m + config.rover_mast_height_m
        };
        const astro::EphemerisState eph = astro::EphemerisEngine::compute_state(jd, obs_coord);

        const double sun_hz_el = dem.compute_horizon_at_azimuth(
            x_km, y_km, config.rover_mast_height_m, eph.sun_horizon.azimuth_deg
        );
        const double earth_hz_el = dem.compute_horizon_at_azimuth(
            x_km, y_km, config.rover_mast_height_m, eph.earth_horizon.azimuth_deg
        );

        const double solar_frac = astro::EphemerisEngine::compute_solar_disk_fraction(
            eph.sun_horizon.elevation_deg, sun_hz_el, eph.sun_distance_au
        );
        const double toa_flux = astro::kSolarConstantWm2 / (eph.sun_distance_au * eph.sun_distance_au);
        const double solar_power_kw =
            (toa_flux * solar_frac * config.rover_solar_area_m2 * config.rover_solar_eff) * 1e-3;

        // Compute rover electrical power draw (avionics + rolling resistance + uphill climb or science drill)
        double draw_kw = config.base_avionics_load_kw;
        if (is_stop) {
            draw_kw += config.science_drill_load_kw;
        } else {
            // Rolling resistance (~0.08) + positive uphill grade work on lunar regolith
            const double tractive_coeff = 0.08 + std::max(0.0, std::sin(grade_rad));
            const double mech_power_kw = (config.rover_mass_kg * kLunarGravityMs2 * speed_ms * tractive_coeff) * 1e-3;
            draw_kw += mech_power_kw / 0.72; // 72% drivetrain efficiency
        }

        if (dt_hours > 0.0) {
            battery_kwh = std::clamp(
                battery_kwh + (solar_power_kw - draw_kw) * dt_hours,
                0.0,
                std::max(0.1, config.rover_battery_kwh)
            );
        }
        const double soc_pct = 100.0 * battery_kwh / std::max(0.1, config.rover_battery_kwh);

        const bool dte_ok = (eph.earth_horizon.elevation_deg - earth_hz_el) >= 0.20;
        const bool relay_ok = dem.has_surface_line_of_sight(
            base_x_km, base_y_km, config.lander_relay_mast_m,
            x_km, y_km, config.rover_mast_height_m
        );
        const bool any_comm = dte_ok || relay_ok;
        const bool hazard = slope_deg > config.max_safe_slope_deg;

        if (solar_frac >= 0.10) ++lit_count;
        if (dte_ok) ++dte_count;
        if (relay_ok) ++relay_count;
        if (any_comm) ++comm_count;

        res.min_battery_soc_pct = std::min(res.min_battery_soc_pct, soc_pct);
        res.max_slope_deg = std::max(res.max_slope_deg, slope_deg);

        res.samples.push_back(TraverseSample{
            .waypoint_index = wp_idx,
            .is_science_stop = is_stop,
            .distance_km = cum_dist_km,
            .elapsed_hours = cum_hours,
            .julian_date = jd,
            .x_km = x_km,
            .y_km = y_km,
            .elev_m = elev_m,
            .slope_deg = slope_deg,
            .solar_disk_fraction = solar_frac,
            .solar_power_kw = solar_power_kw,
            .power_draw_kw = draw_kw,
            .battery_soc_pct = soc_pct,
            .dte_comm_active = dte_ok,
            .lander_relay_active = relay_ok,
            .comm_available = any_comm,
            .slope_hazard = hazard
        });
    };

    // Initial departure sample at Waypoint 0
    evaluate_point(0, false, waypoints[0].x_km, waypoints[0].y_km, 0.0, 0.0);

    for (std::size_t w = 0; w + 1 < waypoints.size(); ++w) {
        const auto& wp0 = waypoints[w];
        const auto& wp1 = waypoints[w + 1];
        const double seg_dist_km = std::hypot(wp1.x_km - wp0.x_km, wp1.y_km - wp0.y_km);
        const int num_sub = std::clamp(static_cast<int>( std::ceil(seg_dist_km / 0.20) ), 2, 120);
        const double sub_dist_km = seg_dist_km / static_cast<double>(num_sub);
        const double sub_dt_hours = sub_dist_km / speed_kmh;

        double prev_elev_m = dem.sample_elevation_m(wp0.x_km, wp0.y_km);
        for (int s = 1; s <= num_sub; ++s) {
            const double u = static_cast<double>(s) / static_cast<double>(num_sub);
            const double x_km = wp0.x_km + u * (wp1.x_km - wp0.x_km);
            const double y_km = wp0.y_km + u * (wp1.y_km - wp0.y_km);
            const double cur_elev_m = dem.sample_elevation_m(x_km, y_km);
            const double grade_rad = std::atan2((cur_elev_m - prev_elev_m) * 1e-3, std::max(1e-4, sub_dist_km));
            prev_elev_m = cur_elev_m;

            cum_dist_km += sub_dist_km;
            cum_hours += sub_dt_hours;
            evaluate_point(static_cast<int>(w + 1), false, x_km, y_km, sub_dt_hours, grade_rad);
        }

        // Science stop dwell time at wp1 (discretized into 0.25-hr intervals)
        if (wp1.science_stop_hours > 0.01) {
            const int stop_steps = std::max(1, static_cast<int>(std::ceil(wp1.science_stop_hours / 0.25)));
            const double stop_dt = wp1.science_stop_hours / static_cast<double>(stop_steps);
            for (int k = 0; k < stop_steps; ++k) {
                cum_hours += stop_dt;
                evaluate_point(static_cast<int>(w + 1), true, wp1.x_km, wp1.y_km, stop_dt, 0.0);
            }
        }
    }

    res.total_distance_km = cum_dist_km;
    res.total_duration_hours = cum_hours;

    const double inv_n = res.samples.empty() ? 0.0 : (100.0 / static_cast<double>(res.samples.size()));
    res.sunlit_pct = static_cast<double>(lit_count) * inv_n;
    res.dte_comm_pct = static_cast<double>(dte_count) * inv_n;
    res.lander_relay_pct = static_cast<double>(relay_count) * inv_n;
    res.combined_comm_pct = static_cast<double>(comm_count) * inv_n;

    const bool bat_ok = (res.min_battery_soc_pct >= 15.0);
    const bool slope_ok = (res.max_slope_deg <= config.max_safe_slope_deg);
    res.mission_feasible = bat_ok && slope_ok;

    if (res.mission_feasible) {
        res.verdict_summary = std::format(
            "FEASIBLE SORTIE: Min Battery {:.1f}% (>=15% reserve), Max Slope {:.1f}° (<={:.0f}°), Comm Coverage {:.1f}% (DTE {:.0f}% / Relay {:.0f}%).",
            res.min_battery_soc_pct, res.max_slope_deg, config.max_safe_slope_deg,
            res.combined_comm_pct, res.dte_comm_pct, res.lander_relay_pct
        );
    } else {
        res.verdict_summary = std::format(
            "HAZARD ALERT: {} {}",
            bat_ok ? "" : std::format("[Battery Depleted / Low Reserve: {:.1f}%] ", res.min_battery_soc_pct),
            slope_ok ? "" : std::format("[Slope Exceeds {:.0f}° Limit: Max {:.1f}°]", config.max_safe_slope_deg, res.max_slope_deg)
        );
    }

    return res;
}

std::expected<void, std::string> MissionAnalyzer::export_traverse_csv(
    const TraverseAnalysisResult& traverse,
    const std::vector<TraverseWaypoint>& waypoints,
    std::string_view filepath
) {
    std::ofstream out{std::string(filepath)};
    if (!out.is_open()) {
        return std::unexpected(std::format("Could not open '{}' for writing", filepath));
    }

    out << "# Artemis Lunar South Pole EVA / Rover Traverse Simulation Profile\n";
    out << std::format("# Waypoints: {} | Total Distance: {:.2f} km | Total Duration: {:.2f} hrs | Verdict: {}\n",
                       waypoints.size(), traverse.total_distance_km, traverse.total_duration_hours, traverse.verdict_summary);
    out << "waypoint_idx,is_science_stop,distance_km,elapsed_hours,utc_timestamp,"
           "x_km,y_km,elev_m,slope_deg,solar_disk_fraction,solar_power_kw,power_draw_kw,battery_soc_pct,"
           "dte_comm_active,lander_relay_active,comm_available\n";

    for (const auto& s : traverse.samples) {
        const auto utc = astro::UtcDateTime::from_julian_date(s.julian_date);
        out << std::format(
            "{},{},{:.3f},{:.3f},\"{}\","
            "{:.3f},{:.3f},{:.1f},{:.2f},{:.3f},{:.3f},{:.3f},{:.2f},"
            "{},{},{}\n",
            s.waypoint_index, s.is_science_stop ? 1 : 0, s.distance_km, s.elapsed_hours, utc.to_iso_string(),
            s.x_km, s.y_km, s.elev_m, s.slope_deg, s.solar_disk_fraction, s.solar_power_kw, s.power_draw_kw, s.battery_soc_pct,
            s.dte_comm_active ? 1 : 0, s.lander_relay_active ? 1 : 0, s.comm_available ? 1 : 0
        );
    }
    return {};
}

} // namespace lunar::mission
