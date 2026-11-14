#pragma once

#include "astro/ephemeris.hpp"
#include "terrain/south_pole_dem.hpp"

#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace lunar::mission {

enum class SolarArrayMode {
    TwoAxisVerticalMast = 0, // Sun-tracking vertical mast (optimal at South Pole)
    CylindricalMast     = 1, // Fixed vertical cylinder (omnidirectional azimuth)
    HorizontalDeck      = 2  // Flat horizontal deck (poor at South Pole grazing angles)
};

struct MissionConfig {
    double start_jd = 2461358.5;        // Default: 2026-11-14 00:00 UTC
    double duration_days = 29.53;       // Default: 1 synodic lunar day (~29.5 days)
    double time_step_hours = 2.0;       // Time resolution for sweep

    // Power & battery subsystem parameters
    SolarArrayMode array_mode = SolarArrayMode::TwoAxisVerticalMast;
    double solar_array_area_m2 = 18.0;  // e.g. Artemis lander / rover mast array
    double solar_efficiency = 0.30;     // Triple-junction GaAs solar cells (~30%)
    double housekeeping_load_kw = 1.10; // Continuous avionics/thermal/science load (kW)
    double battery_capacity_kwh = 48.0; // Rechargeable Li-ion battery bank (kWh)

    // Direct-to-Earth (DTE) communication parameters
    double min_dte_clearance_deg = 0.25; // Minimum clearance above local terrain ridge (deg)

    // Trade-study composite scoring weights [0..1]
    double weight_solar = 0.40;
    double weight_dte_comm = 0.35;
    double weight_darkness_survival = 0.25;
};

struct TimeStepRecord {
    double julian_date = 0.0;
    double elapsed_days = 0.0;

    // Sun state & terrain interaction
    double sun_az_deg = 0.0;
    double sun_el_deg = 0.0;
    double sun_horizon_el_deg = 0.0;
    double sun_clearance_deg = 0.0;
    double solar_disk_fraction = 0.0; // [0.0, 1.0]
    double solar_flux_wm2 = 0.0;
    double electric_power_kw = 0.0;
    double battery_soc_pct = 100.0;

    // Earth state & DTE comm interaction
    double earth_az_deg = 0.0;
    double earth_el_deg = 0.0;
    double earth_horizon_el_deg = 0.0;
    double earth_clearance_deg = 0.0;
    double earth_disk_fraction = 0.0;
    bool dte_comm_active = false;
    double dte_fspl_xband_db = 0.0;

    // Joint operations (Sun illuminated >= 10% AND DTE Comm active)
    bool sun_illuminated = false;
    bool joint_ops_active = false;
};

struct WindowSpan {
    double start_jd = 0.0;
    double end_jd = 0.0;
    double duration_hours = 0.0;
};

struct SiteMissionSummary {
    std::string site_id;
    std::string site_name;
    std::string region_category;
    double lat_deg = 0.0;
    double lon_deg = 0.0;
    double alt_m = 0.0;
    double mast_height_m = 2.5;

    // Aggregate percentages [0..100]
    double sunlight_pct = 0.0;
    double full_sunlight_pct = 0.0;
    double dte_comm_pct = 0.0;
    double joint_ops_pct = 0.0;

    // Power & survival metrics
    double mean_solar_flux_wm2 = 0.0;
    double mean_electric_power_kw = 0.0;
    double peak_electric_power_kw = 0.0;
    double total_energy_generated_kwh = 0.0;
    double max_continuous_darkness_hours = 0.0;
    double min_battery_soc_pct = 100.0;
    bool battery_depleted = false;

    // Comm continuity metrics
    double max_comm_blackout_hours = 0.0;

    // Best continuous joint operations window ("Golden Mission Window")
    WindowSpan best_joint_window{};

    // Overall Mission Suitability Score [0..100]
    double composite_score = 0.0;

    // Full time-series records
    std::vector<TimeStepRecord> timeline;
};

struct DateWindowCandidate {
    std::string label;
    astro::UtcDateTime start_utc{};
    double duration_days = 29.53;
    double sunlight_pct = 0.0;
    double dte_comm_pct = 0.0;
    double joint_ops_pct = 0.0;
    double max_darkness_hours = 0.0;
    double composite_score = 0.0;
};

class MissionAnalyzer {
public:
    // Evaluate a single landing site over the mission configuration window
    [[nodiscard]] static SiteMissionSummary analyze_site(
        const terrain::LandingSite& site,
        const MissionConfig& config
    );

    // Evaluate all landing sites in parallel/batch for side-by-side comparison
    [[nodiscard]] static std::vector<SiteMissionSummary> analyze_all_sites(
        const std::vector<terrain::LandingSite>& sites,
        const MissionConfig& config
    );

    // Sweep 12 consecutive synodic lunar months starting from config.start_jd for a given site
    // to find the optimal launch/landing date window across a full year
    [[nodiscard]] static std::vector<DateWindowCandidate> sweep_annual_windows(
        const terrain::LandingSite& site,
        const MissionConfig& base_config,
        int num_windows = 12
    );

    // Export multi-site comparison & timeline to CSV and Markdown mission brief
    [[nodiscard]] static std::expected<void, std::string> export_comparison_csv(
        const std::vector<SiteMissionSummary>& summaries,
        const MissionConfig& config,
        std::string_view filepath
    );

    [[nodiscard]] static std::expected<void, std::string> export_site_timeline_csv(
        const SiteMissionSummary& summary,
        std::string_view filepath
    );

    [[nodiscard]] static std::expected<void, std::string> export_mission_report_markdown(
        const std::vector<SiteMissionSummary>& summaries,
        const MissionConfig& config,
        std::string_view filepath
    );
};

} // namespace lunar::mission
