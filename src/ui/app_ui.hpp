#pragma once

#include "astro/ephemeris.hpp"
#include "mission/mission_analyzer.hpp"
#include "render/terrain_renderer.hpp"
#include "terrain/south_pole_dem.hpp"

#include <string>
#include <vector>

namespace lunar::ui {

enum class AudienceMode : int {
    MissionPlanner = 0,
    EducatorGuided = 1
};

class AppUI {
public:
    AppUI();

    bool initialize();
    void shutdown();
    void render_frame();

    [[nodiscard]] const terrain::SouthPoleDEM& dem() const noexcept { return dem_; }
    [[nodiscard]] const std::vector<mission::SiteMissionSummary>& summaries() const noexcept { return summaries_; }
    [[nodiscard]] const mission::MissionConfig& config() const noexcept { return config_; }
    [[nodiscard]] const mission::TraverseAnalysisResult& traverse_result() const noexcept { return traverse_result_; }
    [[nodiscard]] const std::vector<mission::TraverseWaypoint>& traverse_waypoints() const noexcept { return traverse_waypoints_; }

    // Export high-res PNG screenshots of all 4 3D LOLA terrain shader layers + optional window capture
    bool export_deck_screenshots(int window_w = 0, int window_h = 0);

private:
    terrain::SouthPoleDEM dem_;
    mission::MissionConfig config_{};
    std::vector<mission::SiteMissionSummary> summaries_;
    std::vector<mission::DateWindowCandidate> annual_sweep_;

    // EVA / Rover Traverse Path Planner state
    mission::TraverseConfig traverse_cfg_{};
    std::vector<mission::TraverseWaypoint> traverse_waypoints_;
    mission::TraverseAnalysisResult traverse_result_{};
    bool show_traverse_on_3d_ = true;

    // Multi-Crater Powered Descent & Touchdown Simulator state
    std::vector<mission::CraterTarget> crater_targets_;
    int selected_crater_idx_ = 0;
    mission::DescentConfig descent_cfg_{};
    mission::CraterLandingResult crater_landing_result_{};
    std::vector<mission::CraterLandingResult> all_crater_results_;
    bool show_descent_on_3d_ = true;

    render::TerrainRenderer renderer_;
    render::Camera3D camera_{};
    render::TerrainColorMode color_mode_ = render::TerrainColorMode::HypsometricLOLA;
    bool enable_shadows_ = true;
    bool show_grid_ = true;
    bool show_feature_labels_ = true;
    bool show_site_pins_ = true;

    AudienceMode audience_mode_ = AudienceMode::MissionPlanner;
    int selected_site_idx_ = 0;
    int compare_site_idx_ = 3; // Default compare: Connecting Ridge vs Malapert Massif
    bool overlay_compare_horizon_ = true;

    // Playback / Time scrubber state
    int current_step_idx_ = 0;
    bool is_playing_ = false;
    float playback_steps_per_sec_ = 12.0f;
    float step_accumulator_ = 0.0f;

    // UI input buffers
    char date_input_buf_[64] = "2026-12-15 00:00";
    char custom_site_name_buf_[64] = "Explorer Alpha";
    double custom_lat_deg_ = -88.95;
    double custom_lon_deg_ = -45.0;
    char csv_path_buf_[256] = "artemis_horizon_export.csv";
    std::string status_banner_msg_ = "Ready — Select a candidate landing site or double-click anywhere on the 3D Lunar South Pole map.";
    bool status_is_error_ = false;

    void recompute_all();
    void recompute_annual_sweep();
    void recompute_traverse();
    void load_preset_traverse(int preset_id);
    void recompute_crater_landing();
    void recompute_all_crater_landings();
    void apply_aerospace_theme();

    void draw_top_control_bar();
    void draw_left_sidebar();
    void draw_horizon_skyplot_panel();
    void draw_3d_terrain_panel();
    void draw_comparison_and_timeline_panel();
    void draw_educator_banner();
};

} // namespace lunar::ui
