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

std::vector<CraterTarget> MissionAnalyzer::build_crater_targets(
    const terrain::SouthPoleDEM& dem
) {
    struct Seed {
        const char* name;
        const char* crater_name;
        const char* zone_type;
        double diam_km;
        double depth_km;
        double lat_deg;
        double lon_deg;
        const char* science;
    };

    const std::array<Seed, 10> seeds = {{
        {
            "Shackleton Crater — Poleward Rim Crest",
            "Shackleton", "Rim Crest", 21.0, 4.2, -89.779, -156.34,
            "Quasi-permanent solar illumination on rim crest directly overlooking Shackleton's cold-trap floor."
        },
        {
            "Shackleton Crater — Deep PSR Floor",
            "Shackleton", "Crater Floor (PSR)", 21.0, 4.2, -89.629, 118.94,
            "Direct access to permanent cryogenic water-ice deposits (~90 K) at -2836 m depth; requires steep rim-clearing descent."
        },
        {
            "Shoemaker Crater — Floor Volatile Basin",
            "Shoemaker", "Crater Floor (PSR)", 51.8, 3.9, -88.100, 44.90,
            "51.8 km ancient impact basin with extensive hydrogen/water-ice signature detected by Lunar Prospector & LEND."
        },
        {
            "Haworth Crater — Rim Saddle Pad",
            "Haworth", "Rim Crest", 51.4, 3.7, -86.883, -18.88,
            "Elevated rim crest overlooking Haworth's PSR floor with strong Earth visibility toward Malapert."
        },
        {
            "Haworth Crater — Central Floor Cold Trap",
            "Haworth", "Crater Floor (PSR)", 51.4, 3.7, -87.450, -4.20,
            "Ultra-cold (<50 K) doubly-shadowed floor basin capable of trapping CO2, NH3, and H2O volatiles."
        },
        {
            "de Gerlache Crater — Eastern Rim Massif",
            "de Gerlache", "Rim Crest", 32.4, 3.6, -88.665, -68.18,
            "Top-tier Artemis III candidate ridge crest offering 100% summer illumination and gentle regolith pad slopes."
        },
        {
            "de Gerlache Crater — Interior Basin Floor",
            "de Gerlache", "Crater Floor (PSR)", 32.4, 3.6, -88.400, -91.60,
            "Deep permanent shadow floor (-2347 m) surrounded by +1800 m massifs; tests steep-angle Lidar Hazard Avoidance."
        },
        {
            "Faustini Crater — Central Floor PSR",
            "Faustini", "Crater Floor (PSR)", 42.5, 3.5, -87.220, 77.00,
            "Eastern South Pole PSR basin (-3304 m) with flat central floor and radar-bright floor deposits."
        },
        {
            "Cabeus Crater — LCROSS Impact Basin Floor",
            "Cabeus", "Basin Floor", 98.0, 4.0, -84.980, -40.50,
            "Historic LCROSS impact basin (-3553 m) where plume spectroscopy confirmed 5.6 wt% water ice and volatile hydrocarbons."
        },
        {
            "Nobile Crater — Highland Rim Pad",
            "Nobile", "Rim Crest", 73.0, 3.6, -85.232, 36.58,
            "High-altitude (+6792 m) Nobile rim plateau adjacent to VIPER exploration region with high Earth elevation."
        }
    }};

    std::vector<CraterTarget> out;
    out.reserve(seeds.size());
    for (const auto& s : seeds) {
        const auto [x_km, y_km] = terrain::SouthPoleDEM::latlon_to_xy_km(s.lat_deg, s.lon_deg);
        const double elev_m = dem.sample_elevation_m(x_km, y_km);
        out.push_back(CraterTarget{
            .name = s.name,
            .crater_name = s.crater_name,
            .zone_type = s.zone_type,
            .crater_diameter_km = s.diam_km,
            .crater_depth_km = s.depth_km,
            .lat_deg = s.lat_deg,
            .lon_deg = s.lon_deg,
            .x_km = x_km,
            .y_km = y_km,
            .elev_m = elev_m,
            .science_rationale = s.science
        });
    }
    return out;
}

CraterLandingResult MissionAnalyzer::analyze_crater_landing(
    const terrain::SouthPoleDEM& dem,
    const CraterTarget& target,
    const DescentConfig& config
) {
    CraterLandingResult res{};
    res.target = target;
    res.approach_azimuth_deg = std::fmod(config.approach_azimuth_deg + 360.0, 360.0);

    const double pad_x = target.x_km;
    const double pad_y = target.y_km;
    const double pad_z_m = dem.sample_elevation_m(pad_x, pad_y);
    res.target.elev_m = pad_z_m;

    const double s_pdi = std::max(30.0, config.pdi_downrange_km);
    const double s_gate = std::clamp(config.pitchover_downrange_km, 4.0, s_pdi * 0.45);
    const double h_low_m = std::max(30.0, config.terminal_vertical_alt_m);
    const double glide_rad = std::clamp(config.approach_glide_angle_deg, 5.0, 45.0) * astro::kDegToRad;
    const double tan_glide = std::tan(glide_rad);

    // Helper: Spacecraft elevation (m above 1737.4 km sphere) at downrange distance s_km for a given tan(glide)
    auto spacecraft_elev_at_s = [&](double s_km, double tan_g) -> double {
        if (s_km <= 0.15) {
            const double u = std::clamp(s_km / 0.15, 0.0, 1.0);
            return pad_z_m + u * h_low_m;
        }
        const double h_gate_m = h_low_m + (s_gate - 0.15) * 1000.0 * tan_g;
        if (s_km <= s_gate) {
            return pad_z_m + h_low_m + (s_km - 0.15) * 1000.0 * tan_g;
        }
        const double h_pdi_m = std::max(config.pdi_altitude_km * 1000.0, h_gate_m + 3500.0);
        const double u = std::clamp((s_km - s_gate) / (s_pdi - s_gate), 0.0, 1.0);
        // Smooth braking altitude curve from High-Gate up to PDI altitude
        const double h_agl = h_gate_m + (h_pdi_m - h_gate_m) * (0.65 * u + 0.35 * u * u);
        return pad_z_m + h_agl;
    };

    // 1. Scan all 72 azimuths (every 5 deg) to build the 360-deg Crater Rim Clearance Rose & find optimal azimuth
    double best_az_deg = res.approach_azimuth_deg;
    double best_min_clear_m = -1e9;

    for (int k = 0; k < 72; ++k) {
        const double az_deg = static_cast<double>(k * 5);
        const double az_rad = az_deg * astro::kDegToRad;
        const double ca = std::cos(az_rad);
        const double sa = std::sin(az_rad);

        double min_clear_m = 1e9;
        for (double s_km = 0.5; s_km <= 45.0; s_km += 0.5) {
            const double x = pad_x + s_km * ca;
            const double y = pad_y + s_km * sa;
            const double terr_m = dem.sample_elevation_m(x, y);
            const double sc_m = spacecraft_elev_at_s(s_km, tan_glide);
            min_clear_m = std::min(min_clear_m, sc_m - terr_m);
        }
        res.azimuth_clearance_profile_m[static_cast<std::size_t>(k)] = min_clear_m;
        if (min_clear_m > best_min_clear_m) {
            best_min_clear_m = min_clear_m;
            best_az_deg = az_deg;
        }
    }
    res.optimal_azimuth_deg = best_az_deg;
    res.optimal_min_clearance_m = best_min_clear_m;

    // 2. Simulate full 3-phase Powered Descent Trajectory along selected approach_azimuth_deg
    const double az_rad = res.approach_azimuth_deg * astro::kDegToRad;
    const double cos_az = std::cos(az_rad);
    const double sin_az = std::sin(az_rad);

    // Compute minimum required glide slope angle along the selected approach azimuth to clear all terrain within [0.5 km, s_gate]
    double max_req_tan = std::tan(6.0 * astro::kDegToRad);
    for (double s_km = 0.5; s_km <= s_gate; s_km += 0.25) {
        const double x = pad_x + s_km * cos_az;
        const double y = pad_y + s_km * sin_az;
        const double terr_m = dem.sample_elevation_m(x, y);
        const double needed_rise_m = (terr_m + config.min_safe_clearance_m) - (pad_z_m + h_low_m);
        if (needed_rise_m > 0.0) {
            const double req_tan = needed_rise_m / ((s_km - 0.15) * 1000.0);
            max_req_tan = std::max(max_req_tan, req_tan);
        }
    }
    res.min_required_glide_angle_deg = std::clamp(std::atan(max_req_tan) * astro::kRadToDeg, 6.0, 45.0);

    constexpr double g_moon = 1.622; // m/s^2
    constexpr double g0 = 9.80665;   // m/s^2
    const double ve = std::max(200.0, config.isp_s) * g0;
    const double max_prop_kg = std::max(100.0, config.wet_mass_kg - config.dry_mass_kg);

    double cur_mass_kg = config.wet_mass_kg;
    double cur_time_s = 0.0;
    double total_dv_ms = 0.0;
    double grav_loss_dv_ms = 0.0;

    res.min_rim_clearance_m = 1e9;
    res.min_clearance_downrange_km = 0.0;

    // Discretize downrange distance from s_pdi down to 0
    std::vector<double> s_grid;
    s_grid.reserve(160);
    for (double s = s_pdi; s > s_gate; s -= 2.0) s_grid.push_back(s);
    for (double s = s_gate; s > 0.15; s -= 0.25) s_grid.push_back(s);
    for (double s = 0.15; s >= 0.0; s -= 0.03) s_grid.push_back(std::max(0.0, s));
    if (s_grid.back() > 1e-4) s_grid.push_back(0.0);

    const double v_pdi = std::max(500.0, config.pdi_velocity_ms);
    const double v_gate = 165.0; // Velocity at High-Gate (16 km downrange)
    const double v_low = 12.0;   // Velocity at Low-Gate (150 m altitude)

    auto speed_at_s = [&](double s_km) -> double {
        if (s_km >= s_gate) {
            const double u = std::clamp((s_km - s_gate) / (s_pdi - s_gate), 0.0, 1.0);
            return std::sqrt(v_gate * v_gate + u * (v_pdi * v_pdi - v_gate * v_gate));
        }
        if (s_km >= 0.15) {
            const double u = std::clamp((s_km - 0.15) / (s_gate - 0.15), 0.0, 1.0);
            return v_low + (v_gate - v_low) * std::pow(u, 0.72);
        }
        const double u = std::clamp(s_km / 0.15, 0.0, 1.0);
        return 1.2 + (v_low - 1.2) * u;
    };

    res.trajectory.reserve(s_grid.size() + 2);

    for (std::size_t i = 0; i < s_grid.size(); ++i) {
        const double s_km = s_grid[i];
        const double x_km = pad_x + s_km * cos_az;
        const double y_km = pad_y + s_km * sin_az;
        const double terr_m = dem.sample_elevation_m(x_km, y_km);
        const double sc_m = spacecraft_elev_at_s(s_km, tan_glide);
        const double agl_m = sc_m - terr_m;

        const double v_ms = speed_at_s(s_km);
        const int phase = (s_km > s_gate) ? 1 : ((s_km > 0.15) ? 2 : 3);

        double dt_s = 0.0;
        double thrust_kn = 0.0;
        double vert_spd_ms = 0.0;
        double pitch_deg = 0.0;

        if (i > 0) {
            const double prev_s = s_grid[i - 1];
            const double prev_sc_m = spacecraft_elev_at_s(prev_s, tan_glide);
            const double prev_v = speed_at_s(prev_s);
            const double ds_m = (prev_s - s_km) * 1000.0;
            const double dz_m = sc_m - prev_sc_m; // negative during descent
            const double path_len_m = std::hypot(ds_m, dz_m);
            const double mean_v = std::max(1.5, 0.5 * (prev_v + v_ms));
            dt_s = path_len_m / mean_v;

            // Flight-path angle gamma (positive downward)
            const double sin_gamma = std::clamp(-dz_m / std::max(0.1, path_len_m), 0.0, 1.0);
            const double decel_kin = std::max(0.0, (prev_v - v_ms) / std::max(0.05, dt_s));
            // Required specific thrust acceleration including lunar gravity vector & pitch cosine loss
            const double pitch_factor = (phase == 1) ? 1.06 : ((phase == 2) ? (1.12 + 0.22 * sin_gamma) : 1.02);
            const double req_accel = std::hypot(decel_kin, g_moon) * pitch_factor;

            const double dv_step = req_accel * dt_s;
            const double grav_step = g_moon * (0.45 + 0.55 * sin_gamma) * dt_s;

            total_dv_ms += dv_step;
            grav_loss_dv_ms += grav_step;
            cur_time_s += dt_s;

            // Rocket equation step: m_next = m_cur * exp(-dv / ve)
            const double next_mass = std::max(config.dry_mass_kg * 0.85, cur_mass_kg * std::exp(-dv_step / ve));
            thrust_kn = std::min(config.max_thrust_kn, (0.5 * (cur_mass_kg + next_mass) * req_accel) * 1e-3);
            cur_mass_kg = next_mass;

            vert_spd_ms = dz_m / std::max(0.05, dt_s);
            pitch_deg = (phase == 1) ? 72.0 : ((phase == 2) ? (42.0 - 20.0 * (1.0 - s_km / s_gate)) : 2.0);
        } else {
            pitch_deg = 78.0;
            thrust_kn = config.max_thrust_kn * 0.92;
            vert_spd_ms = -18.0;
        }

        // Track minimum vertical clearance over crater walls (for downrange >= 0.4 km so final touchdown leg is excluded)
        if (s_km >= 0.40 && s_km <= 50.0) {
            if (agl_m < res.min_rim_clearance_m) {
                res.min_rim_clearance_m = agl_m;
                res.min_clearance_downrange_km = s_km;
            }
        }

        const double prop_rem_kg = cur_mass_kg - config.dry_mass_kg;
        const double prop_rem_pct = std::clamp(100.0 * prop_rem_kg / max_prop_kg, 0.0, 100.0);
        const bool is_rim_hazard = (s_km >= 0.40 && agl_m < config.min_safe_clearance_m);

        res.trajectory.push_back(DescentSample{
            .time_sec = cur_time_s,
            .downrange_km = s_km,
            .x_km = x_km,
            .y_km = y_km,
            .spacecraft_elev_m = sc_m,
            .terrain_elev_m = terr_m,
            .agl_clearance_m = agl_m,
            .velocity_ms = v_ms,
            .vertical_speed_ms = vert_spd_ms,
            .pitch_deg = pitch_deg,
            .thrust_kn = thrust_kn,
            .mass_kg = cur_mass_kg,
            .propellant_remaining_pct = prop_rem_pct,
            .phase = phase,
            .rim_hazard = is_rim_hazard
        });
    }

    // Add Terminal Hazard-Avoidance Hover & Divert burn at Low-Gate / Touchdown
    if (config.hover_divert_seconds > 0.1) {
        const double dt_hover = config.hover_divert_seconds;
        const double dv_hover = (g_moon * 1.15) * dt_hover; // Hover + lateral divert maneuver
        total_dv_ms += dv_hover;
        grav_loss_dv_ms += g_moon * dt_hover;
        cur_time_s += dt_hover;
        cur_mass_kg = std::max(config.dry_mass_kg * 0.85, cur_mass_kg * std::exp(-dv_hover / ve));
        const double prop_rem_pct = std::clamp(100.0 * (cur_mass_kg - config.dry_mass_kg) / max_prop_kg, 0.0, 100.0);

        res.trajectory.push_back(DescentSample{
            .time_sec = cur_time_s,
            .downrange_km = 0.0,
            .x_km = pad_x,
            .y_km = pad_y,
            .spacecraft_elev_m = pad_z_m,
            .terrain_elev_m = pad_z_m,
            .agl_clearance_m = 0.0,
            .velocity_ms = 0.0,
            .vertical_speed_ms = -0.5,
            .pitch_deg = 0.0,
            .thrust_kn = (cur_mass_kg * g_moon) * 1e-3,
            .mass_kg = cur_mass_kg,
            .propellant_remaining_pct = prop_rem_pct,
            .phase = 3,
            .rim_hazard = false
        });
    }

    res.total_duration_sec = cur_time_s;
    res.total_delta_v_ms = total_dv_ms;
    res.gravity_loss_dv_ms = grav_loss_dv_ms;
    res.propellant_used_kg = config.wet_mass_kg - cur_mass_kg;
    res.propellant_margin_kg = cur_mass_kg - config.dry_mass_kg;
    res.propellant_margin_pct = 100.0 * res.propellant_margin_kg / max_prop_kg;

    // 3. Evaluate 3-Sigma Touchdown Dispersion Footprint on the Real LOLA DEM (9x9 grid inside dispersion_radius_m)
    const double disp_km = std::max(0.05, config.dispersion_radius_m * 1e-3);
    const auto [pad_nx, pad_ny, pad_nz] = dem.sample_normal(pad_x, pad_y);
    res.pad_slope_deg = std::acos(std::clamp(static_cast<double>(pad_nz), 0.0, 1.0)) * astro::kRadToDeg;

    double sum_slope = 0.0;
    double max_slope = 0.0;
    double sum_dz_sq = 0.0;
    int total_pts = 0;
    int safe_pts = 0;

    for (int iy = -4; iy <= 4; ++iy) {
        for (int ix = -4; ix <= 4; ++ix) {
            if (ix * ix + iy * iy > 18) continue;
            const double fx = pad_x + (static_cast<double>(ix) / 4.0) * disp_km;
            const double fy = pad_y + (static_cast<double>(iy) / 4.0) * disp_km;
            const double fz = dem.sample_elevation_m(fx, fy);
            const auto [nx, ny, nz] = dem.sample_normal(fx, fy);
            const double slp = std::acos(std::clamp(static_cast<double>(nz), 0.0, 1.0)) * astro::kRadToDeg;

            sum_slope += slp;
            max_slope = std::max(max_slope, slp);
            const double dz = fz - pad_z_m;
            sum_dz_sq += dz * dz;
            ++total_pts;
            if (slp <= config.max_safe_pad_slope_deg) {
                ++safe_pts;
            }
        }
    }

    res.footprint_mean_slope_deg = sum_slope / std::max(1, total_pts);
    res.footprint_max_slope_deg = max_slope;
    res.footprint_roughness_m = std::sqrt(sum_dz_sq / std::max(1, total_pts));
    res.safe_pad_area_pct = 100.0 * static_cast<double>(safe_pts) / std::max(1, total_pts);

    // 4. Evaluate Illumination & Direct-to-Earth Comm at Touchdown
    const astro::SelenographicCoord coord{target.lat_deg, target.lon_deg, pad_z_m};
    const astro::EphemerisState eph = astro::EphemerisEngine::compute_state(config.touchdown_jd, coord);
    const double sun_hz = dem.compute_horizon_at_azimuth(pad_x, pad_y, 2.5, eph.sun_horizon.azimuth_deg);
    const double earth_hz = dem.compute_horizon_at_azimuth(pad_x, pad_y, 2.5, eph.earth_horizon.azimuth_deg);
    const double sun_frac = astro::EphemerisEngine::compute_solar_disk_fraction(
        eph.sun_horizon.elevation_deg, sun_hz, eph.sun_distance_au
    );

    res.touchdown_sunlit = (sun_frac >= 0.05);
    res.touchdown_solar_el_deg = eph.sun_horizon.elevation_deg - sun_hz;
    res.touchdown_dte_comm = ((eph.earth_horizon.elevation_deg - earth_hz) >= 0.20);
    res.touchdown_earth_el_deg = eph.earth_horizon.elevation_deg - earth_hz;
    res.nav_sensor_mode = res.touchdown_sunlit
        ? "Optical TRN Camera + Hazard Avoidance Lidar (Sunlit Pad)"
        : "Active 3D Flash Lidar HDA Only (Dark PSR Crater Floor)";

    // 5. Safety Verdicts & Composite Landing Score
    res.rim_collision = (res.min_rim_clearance_m <= 0.0);
    res.rim_clearance_ok = (res.min_rim_clearance_m >= config.min_safe_clearance_m);
    res.propellant_ok = (res.propellant_margin_pct >= 5.0);
    res.pad_slope_ok = (res.pad_slope_deg <= config.max_safe_pad_slope_deg) && (res.safe_pad_area_pct >= 50.0);
    res.landing_feasible = res.rim_clearance_ok && res.propellant_ok && res.pad_slope_ok;

    const double clear_score = std::clamp(res.min_rim_clearance_m / 600.0, 0.0, 1.0) * 35.0;
    const double slope_score = (res.safe_pad_area_pct / 100.0) * 30.0;
    const double prop_score = std::clamp(res.propellant_margin_pct / 25.0, 0.0, 1.0) * 20.0;
    const double env_score = (res.touchdown_sunlit ? 8.0 : 4.0) + (res.touchdown_dte_comm ? 7.0 : 2.0);
    res.landing_safety_score = std::clamp(clear_score + slope_score + prop_score + env_score, 0.0, 100.0);

    if (res.landing_feasible) {
        res.verdict_summary = std::format(
            "SAFE TOUCHDOWN FEASIBLE: Rim Clearance +{:.0f} m (at {:.1f} km), Pad Slope {:.1f}° ({:.0f}% safe area), Propellant Margin {:.1f}% ({:.0f} kg), ΔV {:.0f} m/s.",
            res.min_rim_clearance_m, res.min_clearance_downrange_km,
            res.pad_slope_deg, res.safe_pad_area_pct,
            res.propellant_margin_pct, res.propellant_margin_kg, res.total_delta_v_ms
        );
    } else {
        std::string reasons;
        if (res.rim_collision) {
            reasons += std::format("[CRATER WALL COLLISION: {:.0f} m at {:.1f} km downrange — increase glide angle >= {:.1f}° or use Az {:.0f}°] ",
                                   res.min_rim_clearance_m, res.min_clearance_downrange_km, res.min_required_glide_angle_deg, res.optimal_azimuth_deg);
        } else if (!res.rim_clearance_ok) {
            reasons += std::format("[LOW RIM CLEARANCE: +{:.0f} m < {:.0f} m limit at {:.1f} km — need glide >= {:.1f}°] ",
                                   res.min_rim_clearance_m, config.min_safe_clearance_m, res.min_clearance_downrange_km, res.min_required_glide_angle_deg);
        }
        if (!res.pad_slope_ok) {
            reasons += std::format("[STEEP PAD HAZARD: Pad {:.1f}°, Safe Footprint Area {:.0f}%] ",
                                   res.pad_slope_deg, res.safe_pad_area_pct);
        }
        if (!res.propellant_ok) {
            reasons += std::format("[LOW PROPELLANT MARGIN: {:.1f}% ({:.0f} kg)]",
                                   res.propellant_margin_pct, res.propellant_margin_kg);
        }
        res.verdict_summary = "LANDING HAZARD ALERT: " + reasons;
    }

    return res;
}

std::vector<CraterLandingResult> MissionAnalyzer::analyze_all_crater_landings(
    const terrain::SouthPoleDEM& dem,
    const DescentConfig& base_config
) {
    const auto targets = build_crater_targets(dem);
    std::vector<CraterLandingResult> out;
    out.reserve(targets.size());

    for (const auto& t : targets) {
        // First pass finds optimal approach azimuth and required glide angle for each crater
        DescentConfig cfg = base_config;
        auto probe = analyze_crater_landing(dem, t, cfg);
        cfg.approach_azimuth_deg = probe.optimal_azimuth_deg;
        // For deep crater floors, automatically use at least the minimum safe rim-clearing glide angle (up to 28 deg)
        cfg.approach_glide_angle_deg = std::clamp(
            std::max(base_config.approach_glide_angle_deg, probe.min_required_glide_angle_deg + 1.0),
            10.0, 28.0
        );
        out.push_back(analyze_crater_landing(dem, t, cfg));
    }
    return out;
}

std::expected<void, std::string> MissionAnalyzer::export_crater_landing_csv(
    const CraterLandingResult& landing,
    std::string_view filepath
) {
    std::ofstream out{std::string(filepath)};
    if (!out.is_open()) {
        return std::unexpected(std::format("Could not open '{}' for writing", filepath));
    }

    out << "# Artemis Lunar South Pole Powered Descent & Crater Landing Trajectory\n";
    out << std::format("# Target: {} ({}, {:.3f} deg S, {:.2f} deg E, {:.0f} m)\n",
                       landing.target.name, landing.target.zone_type,
                       std::abs(landing.target.lat_deg), landing.target.lon_deg, landing.target.elev_m);
    out << std::format("# Approach Azimuth: {:.1f} deg | Total Delta-V: {:.1f} m/s | Min Rim Clearance: {:.1f} m | Verdict: {}\n",
                       landing.approach_azimuth_deg, landing.total_delta_v_ms, landing.min_rim_clearance_m, landing.verdict_summary);
    out << "time_sec,phase,downrange_km,x_km,y_km,spacecraft_elev_m,terrain_elev_m,agl_clearance_m,"
           "velocity_ms,vertical_speed_ms,pitch_deg,thrust_kn,mass_kg,propellant_remaining_pct,rim_hazard\n";

    for (const auto& s : landing.trajectory) {
        out << std::format(
            "{:.1f},{},{:.3f},{:.3f},{:.3f},{:.1f},{:.1f},{:.1f},"
            "{:.2f},{:.2f},{:.1f},{:.2f},{:.1f},{:.2f},{}\n",
            s.time_sec, s.phase, s.downrange_km, s.x_km, s.y_km,
            s.spacecraft_elev_m, s.terrain_elev_m, s.agl_clearance_m,
            s.velocity_ms, s.vertical_speed_ms, s.pitch_deg, s.thrust_kn,
            s.mass_kg, s.propellant_remaining_pct, s.rim_hazard ? 1 : 0
        );
    }
    return {};
}

std::expected<void, std::string> MissionAnalyzer::export_crater_comparison_csv(
    const std::vector<CraterLandingResult>& results,
    std::string_view filepath
) {
    std::ofstream out{std::string(filepath)};
    if (!out.is_open()) {
        return std::unexpected(std::format("Could not open '{}' for writing", filepath));
    }

    out << "crater_target,crater_name,zone_type,lat_deg,lon_deg,elev_m,optimal_azimuth_deg,"
           "req_glide_angle_deg,min_rim_clearance_m,pad_slope_deg,safe_pad_area_pct,roughness_m,"
           "delta_v_ms,propellant_used_kg,propellant_margin_pct,touchdown_sunlit,touchdown_dte_comm,"
           "nav_sensor_mode,landing_feasible,safety_score\n";

    for (const auto& r : results) {
        out << std::format(
            "\"{}\",\"{}\",\"{}\",{:.4f},{:.4f},{:.1f},{:.1f},"
            "{:.1f},{:.1f},{:.2f},{:.1f},{:.1f},"
            "{:.1f},{:.1f},{:.1f},{},{},"
            "\"{}\",{},{:.1f}\n",
            r.target.name, r.target.crater_name, r.target.zone_type,
            r.target.lat_deg, r.target.lon_deg, r.target.elev_m, r.approach_azimuth_deg,
            r.min_required_glide_angle_deg, r.min_rim_clearance_m,
            r.pad_slope_deg, r.safe_pad_area_pct, r.footprint_roughness_m,
            r.total_delta_v_ms, r.propellant_used_kg, r.propellant_margin_pct,
            r.touchdown_sunlit ? 1 : 0, r.touchdown_dte_comm ? 1 : 0,
            r.nav_sensor_mode, r.landing_feasible ? 1 : 0, r.landing_safety_score
        );
    }
    return {};
}

} // namespace lunar::mission
