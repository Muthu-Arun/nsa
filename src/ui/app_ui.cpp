#include "ui/app_ui.hpp"

#include "imgui.h"
#include "imgui_internal.h"
#include "implot.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <format>
#include <numbers>

namespace lunar::ui {

namespace {

ImVec4 color_gold()   { return ImVec4(1.00f, 0.82f, 0.22f, 1.0f); }
ImVec4 color_cyan()   { return ImVec4(0.18f, 0.86f, 0.98f, 1.0f); }
ImVec4 color_green()  { return ImVec4(0.22f, 0.88f, 0.52f, 1.0f); }
ImVec4 color_red()    { return ImVec4(0.96f, 0.32f, 0.36f, 1.0f); }
ImVec4 color_muted()  { return ImVec4(0.62f, 0.68f, 0.78f, 1.0f); }
ImVec4 color_orange() { return ImVec4(0.98f, 0.58f, 0.20f, 1.0f); }

} // namespace

AppUI::AppUI() {
    // Default epoch: 2026-12-15 00:00 UTC (Strong South Pole summer illumination season)
    const astro::UtcDateTime default_dt{2026, 12, 15, 0, 0, 0.0};
    config_.start_jd = default_dt.to_julian_date();
    config_.duration_days = 29.53;
    config_.time_step_hours = 2.0;

    traverse_cfg_.start_jd = config_.start_jd;
    load_preset_traverse(0);

    crater_targets_ = mission::MissionAnalyzer::build_crater_targets(dem_);
    descent_cfg_.touchdown_jd = config_.start_jd;
    descent_cfg_.approach_azimuth_deg = 315.0;
    descent_cfg_.approach_glide_angle_deg = 18.0;

    recompute_all();
    recompute_annual_sweep();
    recompute_traverse();
    recompute_all_crater_landings();
    recompute_crater_landing();
}

bool AppUI::initialize() {
    apply_aerospace_theme();
    return renderer_.initialize(dem_);
}

void AppUI::shutdown() {
    renderer_.shutdown();
}

void AppUI::apply_aerospace_theme() {
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 5.0f;
    style.ChildRounding = 4.0f;
    style.FrameRounding = 4.0f;
    style.GrabRounding = 3.0f;
    style.PopupRounding = 4.0f;
    style.ScrollbarRounding = 4.0f;
    style.TabRounding = 4.0f;
    style.FrameBorderSize = 1.0f;
    style.WindowBorderSize = 1.0f;
    style.ItemSpacing = ImVec2(8.0f, 6.0f);
    style.FramePadding = ImVec2(8.0f, 5.0f);

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_WindowBg]             = ImVec4(0.055f, 0.070f, 0.105f, 1.00f);
    colors[ImGuiCol_ChildBg]              = ImVec4(0.045f, 0.058f, 0.088f, 1.00f);
    colors[ImGuiCol_PopupBg]              = ImVec4(0.070f, 0.090f, 0.135f, 0.98f);
    colors[ImGuiCol_Border]               = ImVec4(0.160f, 0.220f, 0.320f, 0.80f);
    colors[ImGuiCol_FrameBg]              = ImVec4(0.090f, 0.120f, 0.175f, 1.00f);
    colors[ImGuiCol_FrameBgHovered]       = ImVec4(0.130f, 0.180f, 0.260f, 1.00f);
    colors[ImGuiCol_FrameBgActive]        = ImVec4(0.160f, 0.230f, 0.340f, 1.00f);
    colors[ImGuiCol_TitleBg]              = ImVec4(0.040f, 0.052f, 0.080f, 1.00f);
    colors[ImGuiCol_TitleBgActive]        = ImVec4(0.075f, 0.105f, 0.165f, 1.00f);
    colors[ImGuiCol_MenuBarBg]            = ImVec4(0.045f, 0.060f, 0.095f, 1.00f);
    colors[ImGuiCol_Header]               = ImVec4(0.120f, 0.185f, 0.295f, 0.85f);
    colors[ImGuiCol_HeaderHovered]        = ImVec4(0.165f, 0.260f, 0.410f, 0.90f);
    colors[ImGuiCol_HeaderActive]         = ImVec4(0.200f, 0.320f, 0.500f, 1.00f);
    colors[ImGuiCol_Button]               = ImVec4(0.125f, 0.205f, 0.335f, 1.00f);
    colors[ImGuiCol_ButtonHovered]        = ImVec4(0.175f, 0.295f, 0.470f, 1.00f);
    colors[ImGuiCol_ButtonActive]         = ImVec4(0.220f, 0.370f, 0.580f, 1.00f);
    colors[ImGuiCol_Tab]                  = ImVec4(0.080f, 0.115f, 0.180f, 1.00f);
    colors[ImGuiCol_TabHovered]           = ImVec4(0.180f, 0.290f, 0.450f, 1.00f);
    colors[ImGuiCol_TabSelected]          = ImVec4(0.140f, 0.240f, 0.380f, 1.00f);
    colors[ImGuiCol_TabDimmed]            = ImVec4(0.060f, 0.085f, 0.130f, 1.00f);
    colors[ImGuiCol_TabDimmedSelected]    = ImVec4(0.110f, 0.180f, 0.290f, 1.00f);
    colors[ImGuiCol_SliderGrab]           = ImVec4(0.220f, 0.680f, 0.950f, 1.00f);
    colors[ImGuiCol_SliderGrabActive]     = ImVec4(0.350f, 0.820f, 1.000f, 1.00f);
    colors[ImGuiCol_CheckMark]            = ImVec4(0.250f, 0.820f, 0.980f, 1.00f);
    colors[ImGuiCol_TableHeaderBg]        = ImVec4(0.085f, 0.125f, 0.195f, 1.00f);
    colors[ImGuiCol_TableRowBg]           = ImVec4(0.055f, 0.070f, 0.105f, 0.60f);
    colors[ImGuiCol_TableRowBgAlt]        = ImVec4(0.075f, 0.095f, 0.140f, 0.60f);

    ImPlotStyle& pstyle = ImPlot::GetStyle();
    pstyle.PlotBorderSize = 1.0f;
    pstyle.LineWeight = 2.0f;
    pstyle.Colors[ImPlotCol_PlotBg]    = ImVec4(0.035f, 0.045f, 0.072f, 1.00f);
    pstyle.Colors[ImPlotCol_FrameBg]   = ImVec4(0.050f, 0.065f, 0.100f, 1.00f);
    pstyle.Colors[ImPlotCol_AxisGrid]  = ImVec4(0.180f, 0.240f, 0.350f, 0.45f);
}

void AppUI::recompute_all() {
    summaries_ = mission::MissionAnalyzer::analyze_all_sites(dem_.sites(), config_);
    if (selected_site_idx_ >= static_cast<int>(summaries_.size())) {
        selected_site_idx_ = 0;
    }
    if (compare_site_idx_ >= static_cast<int>(summaries_.size())) {
        compare_site_idx_ = 0;
    }
    if (!summaries_.empty() && !summaries_[selected_site_idx_].timeline.empty()) {
        current_step_idx_ = std::clamp(
            current_step_idx_,
            0,
            static_cast<int>(summaries_[selected_site_idx_].timeline.size()) - 1
        );
    } else {
        current_step_idx_ = 0;
    }
}

void AppUI::recompute_annual_sweep() {
    if (dem_.sites().empty()) return;
    const int idx = std::clamp(selected_site_idx_, 0, static_cast<int>(dem_.sites().size()) - 1);
    annual_sweep_ = mission::MissionAnalyzer::sweep_annual_windows(dem_.sites()[idx], config_, 12);
}

void AppUI::load_preset_traverse(int preset_id) {
    traverse_waypoints_.clear();
    auto add_wp = [this](std::string label, double lat_deg, double lon_deg, double stop_hrs) {
        auto [x_km, y_km] = terrain::SouthPoleDEM::latlon_to_xy_km(lat_deg, lon_deg);
        const double elev_m = dem_.sample_elevation_m(x_km, y_km);
        traverse_waypoints_.push_back(mission::TraverseWaypoint{
            .label = std::move(label),
            .x_km = x_km,
            .y_km = y_km,
            .lat_deg = lat_deg,
            .lon_deg = lon_deg,
            .elev_m = elev_m,
            .science_stop_hours = stop_hrs
        });
    };

    if (preset_id == 0) {
        // Preset 0 (Safe Ridge-Crest Sortie): Connecting Ridge Base -> North Ridge Crest -> Shackleton Saddle -> Return
        add_wp("WP1: Connecting Ridge Lander Base", -89.444, -137.56, 0.0);
        add_wp("WP2: North Ridge Crest Station",    -89.480, -138.20, 0.75);
        add_wp("WP3: Shackleton Saddle Overlook",   -89.510, -138.85, 1.50);
        add_wp("WP4: Return to Lander Base",        -89.444, -137.56, 0.0);
    } else {
        // Preset 1 (Steep PSR Interior Hazard Sortie): Shackleton Rim -> Steep Inner Crater Wall PSR -> Return
        add_wp("WP1: Shackleton Rim Base",          -89.779, -156.56, 0.0);
        add_wp("WP2: Inner Crater Rim Lip",         -89.730,  140.00, 1.0);
        add_wp("WP3: Deep PSR Floor Ice Station",   -89.629,  118.94, 3.0);
        add_wp("WP4: Return to Shackleton Rim",     -89.779, -156.56, 0.0);
    }
}

void AppUI::recompute_traverse() {
    traverse_cfg_.start_jd = config_.start_jd;
    if (!summaries_.empty() && !summaries_[selected_site_idx_].timeline.empty()) {
        const int s_idx = std::clamp(
            current_step_idx_, 0, static_cast<int>(summaries_[selected_site_idx_].timeline.size()) - 1
        );
        traverse_cfg_.start_jd = summaries_[selected_site_idx_].timeline[s_idx].julian_date;
    }
    traverse_result_ = mission::MissionAnalyzer::analyze_traverse(dem_, traverse_waypoints_, traverse_cfg_);
}

void AppUI::recompute_crater_landing() {
    if (crater_targets_.empty()) return;
    selected_crater_idx_ = std::clamp(selected_crater_idx_, 0, static_cast<int>(crater_targets_.size()) - 1);
    descent_cfg_.touchdown_jd = config_.start_jd;
    if (!summaries_.empty() && !summaries_[selected_site_idx_].timeline.empty()) {
        const int s_idx = std::clamp(
            current_step_idx_, 0, static_cast<int>(summaries_[selected_site_idx_].timeline.size()) - 1
        );
        descent_cfg_.touchdown_jd = summaries_[selected_site_idx_].timeline[s_idx].julian_date;
    }
    crater_landing_result_ = mission::MissionAnalyzer::analyze_crater_landing(
        dem_, crater_targets_[selected_crater_idx_], descent_cfg_
    );
}

void AppUI::recompute_all_crater_landings() {
    descent_cfg_.touchdown_jd = config_.start_jd;
    all_crater_results_ = mission::MissionAnalyzer::analyze_all_crater_landings(dem_, descent_cfg_);
}

bool AppUI::export_deck_screenshots(int window_w, int window_h) {
    double cur_jd = config_.start_jd;
    if (!summaries_.empty() && !summaries_[selected_site_idx_].timeline.empty()) {
        const int s_idx = std::clamp(
            current_step_idx_, 0, static_cast<int>(summaries_[selected_site_idx_].timeline.size()) - 1
        );
        cur_jd = summaries_[selected_site_idx_].timeline[s_idx].julian_date;
    }

    const astro::SelenographicCoord pole_coord{-90.0, 0.0, 0.0};
    const astro::EphemerisState pole_eph = astro::EphemerisEngine::compute_state(cur_jd, pole_coord);

    const auto& active_site = dem_.sites()[selected_site_idx_];
    const auto [act_x, act_y] = terrain::SouthPoleDEM::latlon_to_xy_km(
        active_site.coord.lat_deg, active_site.coord.lon_deg
    );
    const float act_z = static_cast<float>(active_site.coord.alt_m * 1e-3);

    struct LayerExport {
        render::TerrainColorMode mode;
        const char* filename;
    };
    const std::array<LayerExport, 4> layers = {{
        {render::TerrainColorMode::RealisticRegolith, "screenshots/01_3d_lola_regolith_shadows.png"},
        {render::TerrainColorMode::HypsometricLOLA,   "screenshots/02_3d_lola_hypsometric_elevation.png"},
        {render::TerrainColorMode::IlluminationMask,  "screenshots/03_3d_lola_illumination_vs_psr.png"},
        {render::TerrainColorMode::SlopeHazardMap,    "screenshots/04_3d_lola_slope_hazard_map.png"}
    }};

    bool all_ok = true;
    for (const auto& layer : layers) {
        renderer_.render_to_fbo(
            1280, 800,
            camera_, layer.mode, true, show_grid_,
            pole_eph.sun_horizon, pole_eph.earth_horizon,
            static_cast<float>(act_x), static_cast<float>(act_y), act_z
        );
        auto res = renderer_.save_fbo_png(layer.filename);
        if (!res.has_value()) all_ok = false;
    }

    if (window_w > 0 && window_h > 0) {
        auto wres = render::TerrainRenderer::save_window_png(
            window_w, window_h, "screenshots/00_full_mission_control_dashboard.png"
        );
        if (!wres.has_value()) all_ok = false;
    }

    status_banner_msg_ = all_ok
        ? "Saved high-res Prelims Deck PNGs to ./screenshots/ (01..04 3D LOLA layers + dashboard)!"
        : "Warning: One or more PNG screenshots could not be written.";
    status_is_error_ = !all_ok;
    return all_ok;
}

void AppUI::render_frame() {
    // Advance playback scrubber if playing
    if (is_playing_ && !summaries_.empty()) {
        const auto& tl = summaries_[selected_site_idx_].timeline;
        if (!tl.empty()) {
            step_accumulator_ += ImGui::GetIO().DeltaTime * playback_steps_per_sec_;
            while (step_accumulator_ >= 1.0f) {
                step_accumulator_ -= 1.0f;
                current_step_idx_ = (current_step_idx_ + 1) % static_cast<int>(tl.size());
            }
        }
    }

    draw_top_control_bar();

    // Full-window dockspace below top control bar
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float top_bar_h = (audience_mode_ == AudienceMode::EducatorGuided) ? 118.0f : 76.0f;
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x, viewport->WorkPos.y + top_bar_h));
    ImGui::SetNextWindowSize(ImVec2(viewport->WorkSize.x, viewport->WorkSize.y - top_bar_h));
    ImGui::SetNextWindowViewport(viewport->ID);

    ImGuiWindowFlags host_flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse
                                | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove
                                | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus
                                | ImGuiWindowFlags_NoBackground;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("ArtemisDockHost", nullptr, host_flags);
    ImGui::PopStyleVar(3);

    ImGuiID dockspace_id = ImGui::GetID("ArtemisMainDockSpace");
    if (ImGui::DockBuilderGetNode(dockspace_id) == nullptr) {
        ImGui::DockBuilderRemoveNode(dockspace_id);
        ImGui::DockBuilderAddNode(dockspace_id, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(dockspace_id, ImVec2(viewport->WorkSize.x, viewport->WorkSize.y - top_bar_h));

        ImGuiID dock_main = dockspace_id;
        ImGuiID dock_left = ImGui::DockBuilderSplitNode(dock_main, ImGuiDir_Left, 0.25f, nullptr, &dock_main);
        ImGuiID dock_bottom = ImGui::DockBuilderSplitNode(dock_main, ImGuiDir_Down, 0.37f, nullptr, &dock_main);
        ImGuiID dock_right_top = ImGui::DockBuilderSplitNode(dock_main, ImGuiDir_Right, 0.48f, nullptr, &dock_main);

        ImGui::DockBuilderDockWindow("Mission & Site Controls", dock_left);
        ImGui::DockBuilderDockWindow("360° Horizon Panorama & Polar Skyplot", dock_main);
        ImGui::DockBuilderDockWindow("3D Lunar South Pole Terrain & Shadows", dock_right_top);
        ImGui::DockBuilderDockWindow("Multi-Site Comparison & Timelines", dock_bottom);
        ImGui::DockBuilderFinish(dockspace_id);
    }
    ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_None);
    ImGui::End();

    draw_left_sidebar();
    draw_horizon_skyplot_panel();
    draw_3d_terrain_panel();
    draw_comparison_and_timeline_panel();
}

void AppUI::draw_top_control_bar() {
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float bar_h = (audience_mode_ == AudienceMode::EducatorGuided) ? 118.0f : 76.0f;

    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(ImVec2(viewport->WorkSize.x, bar_h));
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize
                           | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar
                           | ImGuiWindowFlags_NoSavedSettings;

    ImGui::Begin("TopMissionHeader", nullptr, flags);

    // Row 1: Title, Audience Switcher, Live Site Telemetry Badges
    ImGui::TextColored(color_cyan(), "ARTEMIS HORIZON //");
    ImGui::SameLine();
    ImGui::Text("Lunar South Pole Illumination & DTE Comm Planner (C++23)");

    ImGui::SameLine(0.0f, 24.0f);
    ImGui::TextColored(color_muted(), "Mode:");
    ImGui::SameLine();
    if (ImGui::RadioButton("Mission Planner (Eng/Sci)", audience_mode_ == AudienceMode::MissionPlanner)) {
        audience_mode_ = AudienceMode::MissionPlanner;
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("Educator & Public Guided Mode", audience_mode_ == AudienceMode::EducatorGuided)) {
        audience_mode_ = AudienceMode::EducatorGuided;
    }

    if (!summaries_.empty()) {
        const auto& active_sum = summaries_[selected_site_idx_];
        if (!active_sum.timeline.empty()) {
            const int s_idx = std::clamp(current_step_idx_, 0, static_cast<int>(active_sum.timeline.size()) - 1);
            const auto& rec = active_sum.timeline[s_idx];

            ImGui::SameLine(0.0f, 28.0f);
            if (rec.sun_illuminated) {
                ImGui::TextColored(
                    color_gold(),
                    "[ SUN: LIT %.0f%% | +%.2f° | %.2f kW ]",
                    rec.solar_disk_fraction * 100.0,
                    rec.sun_clearance_deg,
                    rec.electric_power_kw
                );
            } else {
                ImGui::TextColored(
                    color_red(),
                    "[ SUN: SHADOWED | %.2f° below ridge | Bat %.0f%% ]",
                    rec.sun_clearance_deg,
                    rec.battery_soc_pct
                );
            }

            ImGui::SameLine(0.0f, 14.0f);
            if (rec.dte_comm_active) {
                ImGui::TextColored(
                    color_cyan(),
                    "[ EARTH DTE: LINK ACTIVE | +%.2f° clear ]",
                    rec.earth_clearance_deg
                );
            } else {
                ImGui::TextColored(
                    color_red(),
                    "[ EARTH DTE: OCCLUDED | %.2f° below ridge ]",
                    rec.earth_clearance_deg
                );
            }

            ImGui::SameLine(0.0f, 14.0f);
            if (rec.joint_ops_active) {
                ImGui::TextColored(color_green(), "[ GOLDEN WINDOW: SUN + DTE ]");
            } else {
                ImGui::TextColored(color_muted(), "[ PARTIAL / ECLIPSE OPS ]");
            }
        }
    }

    // Row 2: Interactive Time Scrubber & Playback Controls
    if (!summaries_.empty() && !summaries_[selected_site_idx_].timeline.empty()) {
        const auto& tl = summaries_[selected_site_idx_].timeline;
        const int max_idx = static_cast<int>(tl.size()) - 1;
        current_step_idx_ = std::clamp(current_step_idx_, 0, max_idx);
        const auto& rec = tl[current_step_idx_];
        const auto cur_utc = astro::UtcDateTime::from_julian_date(rec.julian_date);

        if (ImGui::Button(is_playing_ ? " || Pause " : " > Play Time ")) {
            is_playing_ = !is_playing_;
        }
        ImGui::SameLine();
        if (ImGui::Button(" |< ")) {
            current_step_idx_ = 0;
            is_playing_ = false;
        }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(105.0f);
        ImGui::SliderFloat("Speed", &playback_steps_per_sec_, 1.0f, 40.0f, "%.0f steps/s");

        ImGui::SameLine();
        ImGui::TextColored(
            color_gold(),
            "Epoch: %s (Day %.2f / %.1f)",
            cur_utc.to_iso_string().c_str(),
            rec.elapsed_days,
            config_.duration_days
        );

        ImGui::SameLine();
        ImGui::SetNextItemWidth(340.0f);
        ImGui::SliderInt("##TimeScrubber", &current_step_idx_, 0, max_idx, "Step %d");

        ImGui::SameLine();
        ImGui::TextColored(color_muted(), "Presets:");
        ImGui::SameLine();
        if (ImGui::SmallButton("Summer Solstice Peak (Dec 2026)")) {
            std::snprintf(date_input_buf_, sizeof(date_input_buf_), "2026-12-15 00:00");
            config_.start_jd = astro::UtcDateTime{2026, 12, 15, 0, 0, 0.0}.to_julian_date();
            recompute_all();
            recompute_annual_sweep();
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Winter Eclipse Season (Jun 2027)")) {
            std::snprintf(date_input_buf_, sizeof(date_input_buf_), "2027-06-10 00:00");
            config_.start_jd = astro::UtcDateTime{2027, 6, 10, 0, 0, 0.0}.to_julian_date();
            recompute_all();
            recompute_annual_sweep();
        }
    }

    if (audience_mode_ == AudienceMode::EducatorGuided) {
        draw_educator_banner();
    }

    ImGui::End();
}

void AppUI::draw_educator_banner() {
    ImGui::Separator();
    ImGui::TextColored(color_gold(), "EDUCATOR GUIDED SCENARIOS:");
    ImGui::SameLine();
    if (ImGui::SmallButton("1. Peak of Eternal Light (Connecting Ridge)")) {
        selected_site_idx_ = 0;
        compare_site_idx_ = 8; // Shackleton Floor PSR
        overlay_compare_horizon_ = true;
        status_banner_msg_ =
            "LESSON 1: Connecting Ridge (+2.1 km) stands high above surrounding terrain, receiving >85% summer sunlight, while Shackleton's floor (-3.8 km, dashed curve) is blocked by +10° walls and stays in permanent darkness!";
        status_is_error_ = false;
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("2. Malapert Mountain Earth Relay")) {
        selected_site_idx_ = 3; // Malapert Massif
        compare_site_idx_ = 5; // Peak Near Shackleton
        overlay_compare_horizon_ = true;
        status_banner_msg_ =
            "LESSON 2: Because Earth wobbles in a ±6.7° libration loop near Azimuth 0°, Malapert Massif (0° Lon, +5 km) has an unobstructed view of Earth, whereas farside peaks experience periodic radio blackouts.";
        status_is_error_ = false;
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("3. Why Vertical Solar Masts Beat Flat Panels")) {
        config_.array_mode = mission::SolarArrayMode::TwoAxisVerticalMast;
        recompute_all();
        status_banner_msg_ =
            "LESSON 3: At the South Pole the Sun grazes the horizon at 0°–3°. A flat horizontal panel (sin(el)) loses >95% of solar flux, whereas a vertical mast facing the horizon captures 100% of grazing rays!";
        status_is_error_ = false;
    }
    ImGui::TextWrapped("%s", status_banner_msg_.c_str());
}

void AppUI::draw_left_sidebar() {
    ImGui::Begin("Mission & Site Controls");

    ImGui::TextColored(
        dem_.using_real_lola_data() ? color_green() : color_orange(),
        "DEM: %s", dem_.data_source_label().c_str()
    );
    ImGui::Separator();

    if (ImGui::CollapsingHeader("1. Candidate Landing Sites (A vs B)", ImGuiTreeNodeFlags_DefaultOpen)) {
        const auto& sites = dem_.sites();
        ImGui::TextColored(color_cyan(), "Primary Site (Site A):");
        if (ImGui::BeginCombo("##PrimarySite", sites[selected_site_idx_].name.c_str())) {
            for (int i = 0; i < static_cast<int>(sites.size()); ++i) {
                const bool is_sel = (selected_site_idx_ == i);
                const std::string label = std::format(
                    "{} ({:.2f}°, {:.0f} m)",
                    sites[i].name, sites[i].coord.lat_deg, sites[i].coord.alt_m
                );
                if (ImGui::Selectable(label.c_str(), is_sel)) {
                    selected_site_idx_ = i;
                    recompute_annual_sweep();
                    // Center 3D camera gently toward selected site
                    auto [sx, sy] = terrain::SouthPoleDEM::latlon_to_xy_km(
                        sites[i].coord.lat_deg, sites[i].coord.lon_deg
                    );
                    camera_.target_x_km = static_cast<float>(sx * 0.35);
                    camera_.target_y_km = static_cast<float>(sy * 0.35);
                }
                if (is_sel) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }

        ImGui::TextColored(color_orange(), "Comparison Overlay Site (Site B):");
        if (ImGui::BeginCombo("##CompareSite", sites[compare_site_idx_].name.c_str())) {
            for (int i = 0; i < static_cast<int>(sites.size()); ++i) {
                const bool is_sel = (compare_site_idx_ == i);
                if (ImGui::Selectable(sites[i].name.c_str(), is_sel)) {
                    compare_site_idx_ = i;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::Checkbox("Overlay Site B Horizon on 360° Plot", &overlay_compare_horizon_);

        const auto& active = sites[selected_site_idx_];
        ImGui::Separator();
        ImGui::TextColored(color_gold(), "%s", active.name.c_str());
        ImGui::Text(
            "Coords: %.3f° S, %.2f° E | Elev: %.0f m",
            std::abs(active.coord.lat_deg), active.coord.lon_deg, active.coord.alt_m
        );
        ImGui::TextColored(color_muted(), "Overview: %s", active.description.c_str());
        ImGui::TextColored(color_green(), "Science: %s", active.science_value.c_str());
        ImGui::TextColored(color_cyan(), "Engineering: %s", active.engineering_notes.c_str());

        // Live Mast / Antenna Height adjustment with instant 360-deg horizon re-raycast!
        float mast_m = static_cast<float>(active.mast_height_m);
        if (ImGui::SliderFloat("Solar/Antenna Mast (m)", &mast_m, 0.5f, 30.0f, "%.1f m")) {
            auto& mut_site = dem_.sites_mutable()[selected_site_idx_];
            mut_site.mast_height_m = static_cast<double>(mast_m);
            mut_site.horizon = dem_.compute_horizon_mask(mut_site.coord, mut_site.mast_height_m);
            recompute_all();
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Raising the lander mast elevates the solar array and antenna above nearby boulders and crater lips, immediately re-raycasting the 360° horizon.");
        }
    }

    if (ImGui::CollapsingHeader("2. Mission Date & Epoch Window", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::InputText("Start UTC", date_input_buf_, sizeof(date_input_buf_));
        if (ImGui::Button("Apply Start Date")) {
            auto parsed = astro::UtcDateTime::parse_iso(date_input_buf_);
            if (parsed.has_value()) {
                config_.start_jd = parsed->to_julian_date();
                recompute_all();
                recompute_annual_sweep();
                status_banner_msg_ = std::format("Updated mission start epoch to {}", parsed->to_iso_string());
                status_is_error_ = false;
            } else {
                status_banner_msg_ = parsed.error();
                status_is_error_ = true;
            }
        }

        float dur_days = static_cast<float>(config_.duration_days);
        if (ImGui::SliderFloat("Duration (Days)", &dur_days, 7.0f, 180.0f, "%.1f d")) {
            config_.duration_days = static_cast<double>(dur_days);
            recompute_all();
        }

        float step_hrs = static_cast<float>(config_.time_step_hours);
        if (ImGui::SliderFloat("Step (Hours)", &step_hrs, 0.5f, 6.0f, "%.1f hr")) {
            config_.time_step_hours = static_cast<double>(step_hrs);
            recompute_all();
        }
    }

    if (ImGui::CollapsingHeader("3. Power, Battery & DTE Comm Config", ImGuiTreeNodeFlags_DefaultOpen)) {
        int mode_idx = static_cast<int>(config_.array_mode);
        const char* modes[] = {
            "2-Axis Sun-Tracking Vertical Mast",
            "Omnidirectional Cylindrical Mast",
            "Flat Horizontal Deck (Equatorial Style)"
        };
        if (ImGui::Combo("Array Geometry", &mode_idx, modes, 3)) {
            config_.array_mode = static_cast<mission::SolarArrayMode>(mode_idx);
            recompute_all();
        }

        float area = static_cast<float>(config_.solar_array_area_m2);
        if (ImGui::SliderFloat("Array Area (m²)", &area, 2.0f, 60.0f, "%.1f m²")) {
            config_.solar_array_area_m2 = static_cast<double>(area);
            recompute_all();
        }

        float load_kw = static_cast<float>(config_.housekeeping_load_kw);
        if (ImGui::SliderFloat("Lander Load (kW)", &load_kw, 0.2f, 5.0f, "%.2f kW")) {
            config_.housekeeping_load_kw = static_cast<double>(load_kw);
            recompute_all();
        }

        float bat_kwh = static_cast<float>(config_.battery_capacity_kwh);
        if (ImGui::SliderFloat("Battery (kWh)", &bat_kwh, 5.0f, 250.0f, "%.0f kWh")) {
            config_.battery_capacity_kwh = static_cast<double>(bat_kwh);
            recompute_all();
        }

        float dte_mask = static_cast<float>(config_.min_dte_clearance_deg);
        if (ImGui::SliderFloat("Min DTE Clearance (°)", &dte_mask, -0.5f, 3.0f, "%.2f°")) {
            config_.min_dte_clearance_deg = static_cast<double>(dte_mask);
            recompute_all();
        }
    }

    if (ImGui::CollapsingHeader("4. Add Custom Site / CSV Import & Export")) {
        ImGui::InputText("Site Name", custom_site_name_buf_, sizeof(custom_site_name_buf_));
        float clat = static_cast<float>(custom_lat_deg_);
        float clon = static_cast<float>(custom_lon_deg_);
        if (ImGui::SliderFloat("Latitude (°S)", &clat, -90.0f, -82.0f, "%.3f°")) {
            custom_lat_deg_ = static_cast<double>(clat);
        }
        if (ImGui::SliderFloat("Longitude (°E)", &clon, -180.0f, 180.0f, "%.2f°")) {
            custom_lon_deg_ = static_cast<double>(clon);
        }
        if (ImGui::Button("Raycast & Add Custom Site", ImVec2(-1.0f, 0.0f))) {
            auto new_site = dem_.create_site_at_latlon(
                custom_site_name_buf_, custom_lat_deg_, custom_lon_deg_, 2.5
            );
            dem_.sites_mutable().push_back(std::move(new_site));
            selected_site_idx_ = static_cast<int>(dem_.sites().size()) - 1;
            recompute_all();
            recompute_annual_sweep();
            status_banner_msg_ = std::format(
                "Created & raycasted custom site '{}' at ({:.3f}°, {:.2f}°)",
                custom_site_name_buf_, custom_lat_deg_, custom_lon_deg_
            );
            status_is_error_ = false;
        }

        ImGui::Separator();
        ImGui::InputText("File Path", csv_path_buf_, sizeof(csv_path_buf_));
        if (ImGui::Button("Export Horizon CSV", ImVec2(145.0f, 0.0f))) {
            auto res = terrain::SouthPoleDEM::save_horizon_csv(dem_.sites()[selected_site_idx_], csv_path_buf_);
            status_banner_msg_ = res.has_value()
                ? std::format("Exported 360° horizon profile to '{}'", csv_path_buf_)
                : res.error();
            status_is_error_ = !res.has_value();
        }
        ImGui::SameLine();
        if (ImGui::Button("Import Horizon CSV", ImVec2(-1.0f, 0.0f))) {
            auto res = terrain::SouthPoleDEM::load_horizon_csv(csv_path_buf_);
            if (res.has_value()) {
                dem_.sites_mutable()[selected_site_idx_].horizon = *res;
                recompute_all();
                status_banner_msg_ = std::format("Imported custom horizon mask from '{}'", csv_path_buf_);
                status_is_error_ = false;
            } else {
                status_banner_msg_ = res.error();
                status_is_error_ = true;
            }
        }

        if (ImGui::Button("Export Full Mission Report (.md & .csv)", ImVec2(-1.0f, 0.0f))) {
            auto r1 = mission::MissionAnalyzer::export_comparison_csv(summaries_, config_, "mission_comparison.csv");
            auto r2 = mission::MissionAnalyzer::export_site_timeline_csv(
                summaries_[selected_site_idx_], "active_site_timeline.csv"
            );
            auto r3 = mission::MissionAnalyzer::export_mission_report_markdown(
                summaries_, config_, "mission_trade_study_report.md"
            );
            if (r1 && r2 && r3) {
                status_banner_msg_ = "Exported mission_comparison.csv, active_site_timeline.csv, and mission_trade_study_report.md!";
                status_is_error_ = false;
            } else {
                status_banner_msg_ = "Error exporting one or more report files.";
                status_is_error_ = true;
            }
        }
    }

    ImGui::Separator();
    ImGui::TextColored(status_is_error_ ? color_red() : color_green(), "%s", status_banner_msg_.c_str());

    ImGui::End();
}

void AppUI::draw_horizon_skyplot_panel() {
    ImGui::Begin("360° Horizon Panorama & Polar Skyplot");

    if (summaries_.empty()) {
        ImGui::End();
        return;
    }

    const auto& site_a = dem_.sites()[selected_site_idx_];
    const auto& site_b = dem_.sites()[compare_site_idx_];
    const auto& sum_a = summaries_[selected_site_idx_];

    if (ImGui::BeginTabBar("HorizonViewTabs")) {
        if (ImGui::BeginTabItem("360° Cylindrical Horizon Panorama")) {
            ImGui::TextColored(
                color_muted(),
                "Azimuth Convention: 0° = Nearside / Earthward (0° Lon) | 90° = East (+90°E) | 180° = Farside | 270° = West (-90°W)"
            );

            // Prepare horizon arrays
            std::vector<double> hz_az(terrain::kHorizonBins + 1);
            std::vector<double> hz_el_a(terrain::kHorizonBins + 1);
            std::vector<double> hz_el_b(terrain::kHorizonBins + 1);
            for (int i = 0; i < terrain::kHorizonBins; ++i) {
                hz_az[i] = site_a.horizon.samples[i].azimuth_deg;
                hz_el_a[i] = site_a.horizon.samples[i].elevation_deg;
                hz_el_b[i] = site_b.horizon.samples[i].elevation_deg;
            }
            hz_az[terrain::kHorizonBins] = 360.0;
            hz_el_a[terrain::kHorizonBins] = hz_el_a[0];
            hz_el_b[terrain::kHorizonBins] = hz_el_b[0];

            // Prepare Sun & Earth trajectories across the mission window
            std::vector<double> sun_lit_az, sun_lit_el;
            std::vector<double> sun_dark_az, sun_dark_el;
            std::vector<double> earth_az, earth_el;

            sun_lit_az.reserve(sum_a.timeline.size());
            sun_lit_el.reserve(sum_a.timeline.size());
            sun_dark_az.reserve(sum_a.timeline.size());
            sun_dark_el.reserve(sum_a.timeline.size());
            earth_az.reserve(sum_a.timeline.size());
            earth_el.reserve(sum_a.timeline.size());

            for (const auto& r : sum_a.timeline) {
                if (r.sun_illuminated) {
                    sun_lit_az.push_back(r.sun_az_deg);
                    sun_lit_el.push_back(r.sun_el_deg);
                } else {
                    sun_dark_az.push_back(r.sun_az_deg);
                    sun_dark_el.push_back(r.sun_el_deg);
                }
                earth_az.push_back(r.earth_az_deg);
                earth_el.push_back(r.earth_el_deg);
            }

            const ImVec2 avail = ImGui::GetContentRegionAvail();
            if (ImPlot::BeginPlot("##PanoramaPlot", ImVec2(avail.x, avail.y - 6.0f))) {
                ImPlot::SetupAxes("Azimuth (deg) — [0°/360° = Earthward Nearside, 180° = Farside]", "Elevation Angle (deg)");
                ImPlot::SetupAxesLimits(0.0, 360.0, -8.0, 14.0, ImGuiCond_FirstUseEver);

                // Zero-degree geometric horizon reference line
                const double zero_x[2] = {0.0, 360.0};
                const double zero_y[2] = {0.0, 0.0};
                ImPlot::SetNextLineStyle(ImVec4(0.5f, 0.55f, 0.65f, 0.45f), 1.0f);
                ImPlot::PlotLine("0° Geometric Horizon", zero_x, zero_y, 2);

                // Shaded Primary Terrain Horizon Silhouette (Site A)
                ImPlot::SetNextFillStyle(ImVec4(0.24f, 0.34f, 0.48f, 0.62f));
                ImPlot::PlotShaded(
                    std::format("Terrain Mask: {}", site_a.name).c_str(),
                    hz_az.data(), hz_el_a.data(), static_cast<int>(hz_az.size()), -15.0
                );
                ImPlot::SetNextLineStyle(ImVec4(0.45f, 0.68f, 0.95f, 1.0f), 2.2f);
                ImPlot::PlotLine(
                    std::format("Horizon Crest: {}", site_a.name).c_str(),
                    hz_az.data(), hz_el_a.data(), static_cast<int>(hz_az.size())
                );

                // Optional Comparison Site B Terrain Horizon Overlay
                if (overlay_compare_horizon_ && compare_site_idx_ != selected_site_idx_) {
                    ImPlot::SetNextLineStyle(color_orange(), 1.8f);
                    ImPlot::PlotLine(
                        std::format("Compare Horizon: {}", site_b.name).c_str(),
                        hz_az.data(), hz_el_b.data(), static_cast<int>(hz_az.size())
                    );
                }

                // Sun trajectory points (illuminated vs occluded)
                if (!sun_lit_az.empty()) {
                    ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 2.5f, color_gold(), IMPLOT_AUTO, color_gold());
                    ImPlot::PlotScatter(
                        "Sun Path (Illuminated)",
                        sun_lit_az.data(), sun_lit_el.data(), static_cast<int>(sun_lit_az.size())
                    );
                }
                if (!sun_dark_az.empty()) {
                    ImPlot::SetNextMarkerStyle(
                        ImPlotMarker_Circle, 2.2f,
                        ImVec4(0.85f, 0.25f, 0.28f, 0.75f), IMPLOT_AUTO, ImVec4(0.85f, 0.25f, 0.28f, 0.75f)
                    );
                    ImPlot::PlotScatter(
                        "Sun Path (Occluded by Terrain)",
                        sun_dark_az.data(), sun_dark_el.data(), static_cast<int>(sun_dark_az.size())
                    );
                }

                // Earth libration trajectory
                if (!earth_az.empty()) {
                    ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 2.2f, color_cyan(), IMPLOT_AUTO, color_cyan());
                    ImPlot::PlotScatter(
                        "Earth Libration Zone",
                        earth_az.data(), earth_el.data(), static_cast<int>(earth_az.size())
                    );
                }

                // Current Scrubbed Instantaneous Sun & Earth Disks
                if (!sum_a.timeline.empty()) {
                    const int s_idx = std::clamp(current_step_idx_, 0, static_cast<int>(sum_a.timeline.size()) - 1);
                    const auto& cur = sum_a.timeline[s_idx];

                    ImPlot::SetNextMarkerStyle(
                        ImPlotMarker_Circle, 9.0f,
                        cur.sun_illuminated ? color_gold() : color_red(),
                        2.0f, ImVec4(1.0f, 1.0f, 1.0f, 0.95f)
                    );
                    ImPlot::PlotScatter("Current Sun Position", &cur.sun_az_deg, &cur.sun_el_deg, 1);

                    ImPlot::SetNextMarkerStyle(
                        ImPlotMarker_Diamond, 9.0f,
                        cur.dte_comm_active ? color_cyan() : color_red(),
                        2.0f, ImVec4(1.0f, 1.0f, 1.0f, 0.95f)
                    );
                    ImPlot::PlotScatter("Current Earth Position", &cur.earth_az_deg, &cur.earth_el_deg, 1);
                }

                ImPlot::EndPlot();
            }
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Polar Grazing Skyplot Dome")) {
            ImGui::TextColored(
                color_muted(),
                "Top-Down Polar Projection of the Grazing Horizon Band (-10° to +15° Elevation). Outer Ring = -10°, Inner Ring = +15°."
            );

            // Map (azimuth_deg, elevation_deg) -> polar (x, y) where radius r = 15.0 - elevation_deg
            auto to_polar_xy = [](double az_deg, double el_deg) -> std::pair<double, double> {
                const double r = std::clamp(15.0 - el_deg, 1.0, 28.0);
                // Put Azimuth 0° (Earthward) at top (+Y), Azimuth 90° (East) at right (+X)
                const double rad = az_deg * astro::kDegToRad;
                return {r * std::sin(rad), r * std::cos(rad)};
            };

            std::vector<double> px_a(terrain::kHorizonBins + 1), py_a(terrain::kHorizonBins + 1);
            for (int i = 0; i < terrain::kHorizonBins; ++i) {
                auto [x, y] = to_polar_xy(
                    site_a.horizon.samples[i].azimuth_deg,
                    site_a.horizon.samples[i].elevation_deg
                );
                px_a[i] = x;
                py_a[i] = y;
            }
            px_a[terrain::kHorizonBins] = px_a[0];
            py_a[terrain::kHorizonBins] = py_a[0];

            std::vector<double> sx_lit, sy_lit, sx_dark, sy_dark, ex_pts, ey_pts;
            for (const auto& r : sum_a.timeline) {
                auto [sx, sy] = to_polar_xy(r.sun_az_deg, r.sun_el_deg);
                if (r.sun_illuminated) {
                    sx_lit.push_back(sx); sy_lit.push_back(sy);
                } else {
                    sx_dark.push_back(sx); sy_dark.push_back(sy);
                }
                auto [ex, ey] = to_polar_xy(r.earth_az_deg, r.earth_el_deg);
                ex_pts.push_back(ex); ey_pts.push_back(ey);
            }

            const ImVec2 avail = ImGui::GetContentRegionAvail();
            if (ImPlot::BeginPlot("##PolarSkyplot", ImVec2(avail.x, avail.y - 6.0f), ImPlotFlags_Equal)) {
                ImPlot::SetupAxes("West (-X)  <--->  East (+X)", "Farside (-Y)  <--->  Earthward 0° (+Y)");
                ImPlot::SetupAxesLimits(-26.0, 26.0, -26.0, 26.0, ImGuiCond_FirstUseEver);

                // Draw 0° elevation reference circle (r = 15.0)
                std::array<double, 181> c0_x{}, c0_y{};
                for (int i = 0; i <= 180; ++i) {
                    auto [x, y] = to_polar_xy(i * 2.0, 0.0);
                    c0_x[i] = x; c0_y[i] = y;
                }
                ImPlot::SetNextLineStyle(ImVec4(0.55f, 0.62f, 0.72f, 0.45f), 1.2f);
                ImPlot::PlotLine("0° Elevation Ring", c0_x.data(), c0_y.data(), 181);

                ImPlot::SetNextLineStyle(ImVec4(0.45f, 0.68f, 0.95f, 1.0f), 2.2f);
                ImPlot::PlotLine("Terrain Horizon Mask", px_a.data(), py_a.data(), static_cast<int>(px_a.size()));

                if (!sx_lit.empty()) {
                    ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 2.6f, color_gold(), IMPLOT_AUTO, color_gold());
                    ImPlot::PlotScatter("Sun (Lit)", sx_lit.data(), sy_lit.data(), static_cast<int>(sx_lit.size()));
                }
                if (!sx_dark.empty()) {
                    ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 2.2f, color_red(), IMPLOT_AUTO, color_red());
                    ImPlot::PlotScatter("Sun (Shadowed)", sx_dark.data(), sy_dark.data(), static_cast<int>(sx_dark.size()));
                }
                if (!ex_pts.empty()) {
                    ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 2.5f, color_cyan(), IMPLOT_AUTO, color_cyan());
                    ImPlot::PlotScatter("Earth Libration Loop", ex_pts.data(), ey_pts.data(), static_cast<int>(ex_pts.size()));
                }

                if (!sum_a.timeline.empty()) {
                    const int s_idx = std::clamp(current_step_idx_, 0, static_cast<int>(sum_a.timeline.size()) - 1);
                    const auto& cur = sum_a.timeline[s_idx];
                    auto [csx, csy] = to_polar_xy(cur.sun_az_deg, cur.sun_el_deg);
                    auto [cex, cey] = to_polar_xy(cur.earth_az_deg, cur.earth_el_deg);

                    ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 9.0f, color_gold(), 2.0f, ImVec4(1, 1, 1, 1));
                    ImPlot::PlotScatter("Now: Sun", &csx, &csy, 1);

                    ImPlot::SetNextMarkerStyle(ImPlotMarker_Diamond, 9.0f, color_cyan(), 2.0f, ImVec4(1, 1, 1, 1));
                    ImPlot::PlotScatter("Now: Earth", &cex, &cey, 1);
                }

                ImPlot::EndPlot();
            }
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::End();
}

void AppUI::draw_3d_terrain_panel() {
    ImGui::Begin("3D Lunar South Pole Terrain & Shadows");

    // Top mini-toolbar for 3D viewer settings
    ImGui::SetNextItemWidth(175.0f);
    int cm = static_cast<int>(color_mode_);
    const char* color_modes[] = {
        "Realistic Regolith",
        "LOLA Hypsometric Elev",
        "Illumination vs PSR Mask",
        "Slope Hazard Map"
    };
    if (ImGui::Combo("Layer", &cm, color_modes, 4)) {
        color_mode_ = static_cast<render::TerrainColorMode>(cm);
    }
    ImGui::SameLine();
    ImGui::Checkbox("Shadows", &enable_shadows_);
    ImGui::SameLine();
    ImGui::Checkbox("Grid", &show_grid_);
    ImGui::SameLine();
    ImGui::Checkbox("Labels", &show_feature_labels_);
    ImGui::SameLine();
    ImGui::Checkbox("EVA Route", &show_traverse_on_3d_);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(85.0f);
    ImGui::SliderFloat("Exag", &camera_.vertical_exaggeration, 1.0f, 6.0f, "%.1fx");
    ImGui::SameLine();
    if (ImGui::SmallButton("Reset Cam")) {
        camera_ = render::Camera3D{};
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Capture PNGs")) {
        ImGuiViewport* vp = ImGui::GetMainViewport();
        export_deck_screenshots(static_cast<int>(vp->Size.x), static_cast<int>(vp->Size.y));
    }

    ImGui::TextColored(
        color_muted(),
        "Left-Drag Orbit | Right-Drag Pan | Double-Click: New Site | Shift+Click: Add EVA Rover Waypoint!"
    );

    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const int vp_w = std::max(64, static_cast<int>(avail.x));
    const int vp_h = std::max(64, static_cast<int>(avail.y));

    // Compute South Pole Sun & Earth horizon vectors at current scrubbed time
    double cur_jd = config_.start_jd;
    if (!summaries_.empty() && !summaries_[selected_site_idx_].timeline.empty()) {
        const int s_idx = std::clamp(
            current_step_idx_, 0, static_cast<int>(summaries_[selected_site_idx_].timeline.size()) - 1
        );
        cur_jd = summaries_[selected_site_idx_].timeline[s_idx].julian_date;
    }

    const astro::SelenographicCoord pole_coord{-90.0, 0.0, 0.0};
    const astro::EphemerisState pole_eph = astro::EphemerisEngine::compute_state(cur_jd, pole_coord);

    const auto& active_site = dem_.sites()[selected_site_idx_];
    const auto [act_x, act_y] = terrain::SouthPoleDEM::latlon_to_xy_km(
        active_site.coord.lat_deg, active_site.coord.lon_deg
    );
    const float act_z = static_cast<float>(active_site.coord.alt_m * 1e-3);

    renderer_.render_to_fbo(
        vp_w, vp_h,
        camera_, color_mode_, enable_shadows_, show_grid_,
        pole_eph.sun_horizon, pole_eph.earth_horizon,
        static_cast<float>(act_x), static_cast<float>(act_y), act_z
    );

    const ImVec2 img_pos = ImGui::GetCursorScreenPos();
    ImGui::Image(
        static_cast<ImTextureID>(static_cast<uintptr_t>(renderer_.fbo_texture())),
        ImVec2(static_cast<float>(vp_w), static_cast<float>(vp_h)),
        ImVec2(0.0f, 1.0f),
        ImVec2(1.0f, 0.0f)
    );

    // Handle 3D camera mouse interaction over the viewport image
    if (ImGui::IsItemHovered()) {
        ImGuiIO& io = ImGui::GetIO();
        if (ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
            camera_.yaw_deg -= io.MouseDelta.x * 0.35f;
            camera_.pitch_deg = std::clamp(camera_.pitch_deg + io.MouseDelta.y * 0.30f, 6.0f, 88.0f);
        }
        if (ImGui::IsMouseDragging(ImGuiMouseButton_Right)) {
            const float yaw_rad = camera_.yaw_deg * static_cast<float>(astro::kDegToRad);
            const float pan_scale = camera_.distance_km * 0.0015f;
            camera_.target_x_km += (-std::sin(yaw_rad) * io.MouseDelta.x - std::cos(yaw_rad) * io.MouseDelta.y) * pan_scale;
            camera_.target_y_km += ( std::cos(yaw_rad) * io.MouseDelta.x - std::sin(yaw_rad) * io.MouseDelta.y) * pan_scale;
        }
        if (std::abs(io.MouseWheel) > 0.01f) {
            camera_.distance_km = std::clamp(camera_.distance_km * (1.0f - io.MouseWheel * 0.10f), 25.0f, 520.0f);
        }

        // Shift + Left-Click on 3D surface to append an EVA / Rover Traverse Waypoint!
        if (io.KeyShift && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            const float local_mx = io.MousePos.x - img_pos.x;
            const float local_my = io.MousePos.y - img_pos.y;
            auto picked = renderer_.pick_surface_xy_km(local_mx, local_my, vp_w, vp_h, dem_, camera_);
            if (picked.has_value()) {
                auto [px_km, py_km] = *picked;
                auto [plat, plon] = terrain::SouthPoleDEM::xy_km_to_latlon(px_km, py_km);
                const double pelev = dem_.sample_elevation_m(px_km, py_km);
                const int wp_num = static_cast<int>(traverse_waypoints_.size()) + 1;
                traverse_waypoints_.push_back(mission::TraverseWaypoint{
                    .label = std::format("WP{}: ({:.2f}°S, {:.1f}°E)", wp_num, std::abs(plat), plon),
                    .x_km = px_km,
                    .y_km = py_km,
                    .lat_deg = plat,
                    .lon_deg = plon,
                    .elev_m = pelev,
                    .science_stop_hours = 1.0
                });
                recompute_traverse();
                status_banner_msg_ = std::format(
                    "Added EVA Rover Waypoint WP{} at ({:.3f}°S, {:.2f}°E, {:.0f} m)!",
                    wp_num, std::abs(plat), plon, pelev
                );
                status_is_error_ = false;
            }
        }

        // Double-click on 3D surface to spawn and raycast a custom exploration landing site!
        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            const float local_mx = io.MousePos.x - img_pos.x;
            const float local_my = io.MousePos.y - img_pos.y;
            auto picked = renderer_.pick_surface_xy_km(local_mx, local_my, vp_w, vp_h, dem_, camera_);
            if (picked.has_value()) {
                auto [px_km, py_km] = *picked;
                auto [plat, plon] = terrain::SouthPoleDEM::xy_km_to_latlon(px_km, py_km);
                const int custom_num = static_cast<int>(dem_.sites().size()) - 8;
                const std::string cname = std::format("Picked Site #{}", std::max(1, custom_num));
                auto new_site = dem_.create_site_at_latlon(cname, plat, plon, 2.5);
                dem_.sites_mutable().push_back(std::move(new_site));
                selected_site_idx_ = static_cast<int>(dem_.sites().size()) - 1;
                recompute_all();
                recompute_annual_sweep();
                status_banner_msg_ = std::format(
                    "Raycasted new 360° horizon at '{}' ({:.3f}° S, {:.2f}° E)!",
                    cname, std::abs(plat), plon
                );
                status_is_error_ = false;
            }
        }
    }

    // Draw overlay pins and feature labels using ImGui DrawList
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (show_feature_labels_) {
        for (const auto& f : dem_.features()) {
            const double z_km = dem_.sample_elevation_m(f.x_km, f.y_km) * 1e-3;
            const auto proj = renderer_.project_to_screen(f.x_km, f.y_km, z_km, vp_w, vp_h);
            if (!proj.visible) continue;
            const ImVec2 p(img_pos.x + proj.screen_x, img_pos.y + proj.screen_y);
            const ImU32 col = (f.type == "Crater")
                            ? IM_COL32(175, 200, 235, 195)
                            : IM_COL32(245, 215, 150, 215);
            dl->AddText(ImVec2(p.x + 4.0f, p.y - 6.0f), col, f.name.c_str());
        }
    }

    if (show_site_pins_) {
        const auto& sites = dem_.sites();
        for (int i = 0; i < static_cast<int>(sites.size()); ++i) {
            const auto [sx, sy] = terrain::SouthPoleDEM::latlon_to_xy_km(
                sites[i].coord.lat_deg, sites[i].coord.lon_deg
            );
            const double sz = sites[i].coord.alt_m * 1e-3;
            const auto proj = renderer_.project_to_screen(sx, sy, sz, vp_w, vp_h);
            if (!proj.visible) continue;

            const ImVec2 p(img_pos.x + proj.screen_x, img_pos.y + proj.screen_y);
            const bool is_primary = (i == selected_site_idx_);
            const bool is_compare = (i == compare_site_idx_ && overlay_compare_horizon_);

            const ImU32 pin_col = is_primary
                ? IM_COL32(45, 250, 175, 255)
                : (is_compare ? IM_COL32(255, 155, 50, 255) : IM_COL32(70, 210, 255, 220));
            const float radius = is_primary ? 6.5f : 4.5f;

            dl->AddCircleFilled(p, radius, pin_col);
            dl->AddCircle(p, radius + 1.5f, IM_COL32(10, 15, 25, 240), 0, 1.5f);
            if (is_primary || is_compare) {
                dl->AddText(ImVec2(p.x + 8.0f, p.y - 8.0f), pin_col, sites[i].name.c_str());
            }
        }
    }

    // Draw 3D EVA / Rover Traverse Path & Waypoint Badges
    if (show_traverse_on_3d_ && !traverse_result_.samples.empty()) {
        for (std::size_t i = 0; i + 1 < traverse_result_.samples.size(); ++i) {
            const auto& s0 = traverse_result_.samples[i];
            const auto& s1 = traverse_result_.samples[i + 1];
            const auto p0 = renderer_.project_to_screen(s0.x_km, s0.y_km, s0.elev_m * 1e-3, vp_w, vp_h);
            const auto p1 = renderer_.project_to_screen(s1.x_km, s1.y_km, s1.elev_m * 1e-3, vp_w, vp_h);
            if (!p0.visible || !p1.visible) continue;

            const bool seg_lit = (s1.solar_disk_fraction >= 0.10);
            const bool seg_safe = !s1.slope_hazard && s1.comm_available;
            const ImU32 seg_col = !seg_safe
                ? IM_COL32(255, 75, 85, 245)
                : (seg_lit ? IM_COL32(255, 225, 55, 245) : IM_COL32(185, 115, 255, 240));

            dl->AddLine(
                ImVec2(img_pos.x + p0.screen_x, img_pos.y + p0.screen_y),
                ImVec2(img_pos.x + p1.screen_x, img_pos.y + p1.screen_y),
                seg_col, 3.0f
            );
        }

        for (std::size_t w = 0; w < traverse_waypoints_.size(); ++w) {
            const auto& wp = traverse_waypoints_[w];
            const auto proj = renderer_.project_to_screen(wp.x_km, wp.y_km, wp.elev_m * 1e-3, vp_w, vp_h);
            if (!proj.visible) continue;
            const ImVec2 p(img_pos.x + proj.screen_x, img_pos.y + proj.screen_y);
            dl->AddCircleFilled(p, 5.5f, IM_COL32(255, 195, 40, 255));
            dl->AddCircle(p, 7.0f, IM_COL32(15, 20, 35, 255), 0, 1.8f);
            dl->AddText(
                ImVec2(p.x + 8.0f, p.y - 7.0f),
                IM_COL32(255, 230, 110, 255),
                std::format("WP{}", w + 1).c_str()
            );
        }
    }

    // Draw 3D Crater Powered Descent Trajectory Arc & Touchdown Pad
    if (show_descent_on_3d_ && !crater_landing_result_.trajectory.empty()) {
        const auto& traj = crater_landing_result_.trajectory;
        for (std::size_t i = 0; i + 1 < traj.size(); ++i) {
            const auto& s0 = traj[i];
            const auto& s1 = traj[i + 1];
            const auto p0 = renderer_.project_to_screen(s0.x_km, s0.y_km, s0.spacecraft_elev_m * 1e-3, vp_w, vp_h);
            const auto p1 = renderer_.project_to_screen(s1.x_km, s1.y_km, s1.spacecraft_elev_m * 1e-3, vp_w, vp_h);
            if (!p0.visible || !p1.visible) continue;

            ImU32 arc_col = IM_COL32(80, 235, 255, 235);
            if (s1.rim_hazard) {
                arc_col = IM_COL32(255, 65, 75, 255); // Red crater wall collision / clearance warning
            } else if (s1.phase == 1) {
                arc_col = IM_COL32(255, 185, 55, 225); // Braking phase (Gold/Amber)
            } else if (s1.phase == 2) {
                arc_col = IM_COL32(65, 245, 190, 245); // Approach over crater rim (Cyan-Green)
            } else {
                arc_col = IM_COL32(255, 110, 245, 255); // Terminal vertical descent (Magenta)
            }

            dl->AddLine(
                ImVec2(img_pos.x + p0.screen_x, img_pos.y + p0.screen_y),
                ImVec2(img_pos.x + p1.screen_x, img_pos.y + p1.screen_y),
                arc_col, 2.8f
            );
        }

        // Draw Touchdown Target Beacon on Crater Floor/Rim
        const auto& tgt = crater_landing_result_.target;
        const auto td_proj = renderer_.project_to_screen(tgt.x_km, tgt.y_km, tgt.elev_m * 1e-3, vp_w, vp_h);
        if (td_proj.visible) {
            const ImVec2 p(img_pos.x + td_proj.screen_x, img_pos.y + td_proj.screen_y);
            const ImU32 td_col = crater_landing_result_.landing_feasible
                ? IM_COL32(60, 255, 155, 255)
                : IM_COL32(255, 75, 85, 255);
            dl->AddCircle(p, 10.0f, td_col, 24, 2.2f);
            dl->AddCircleFilled(p, 4.5f, td_col);
            dl->AddText(
                ImVec2(p.x + 12.0f, p.y - 8.0f),
                td_col,
                std::format("TOUCHDOWN: {}", tgt.crater_name).c_str()
            );
        }
    }

    // Legend overlay for 3D vectors in top-left of 3D viewport
    dl->AddRectFilled(
        ImVec2(img_pos.x + 8.0f, img_pos.y + 8.0f),
        ImVec2(img_pos.x + 258.0f, img_pos.y + 66.0f),
        IM_COL32(10, 14, 24, 205), 4.0f
    );
    dl->AddText(
        ImVec2(img_pos.x + 14.0f, img_pos.y + 13.0f),
        IM_COL32(255, 215, 65, 255),
        std::format("Gold Ray: Sun (Az {:.1f}°, El {:.2f}°)", pole_eph.sun_horizon.azimuth_deg, pole_eph.sun_horizon.elevation_deg).c_str()
    );
    dl->AddText(
        ImVec2(img_pos.x + 14.0f, img_pos.y + 30.0f),
        IM_COL32(55, 220, 255, 255),
        std::format("Cyan Ray: Earth (Az {:.1f}°, El {:.2f}°)", pole_eph.earth_horizon.azimuth_deg, pole_eph.earth_horizon.elevation_deg).c_str()
    );
    dl->AddText(
        ImVec2(img_pos.x + 14.0f, img_pos.y + 47.0f),
        IM_COL32(75, 250, 175, 255),
        "Green Beacon: Active Landing Site"
    );

    ImGui::End();
}

void AppUI::draw_comparison_and_timeline_panel() {
    ImGui::Begin("Multi-Site Comparison & Timelines");

    if (summaries_.empty()) {
        ImGui::End();
        return;
    }

    if (ImGui::BeginTabBar("BottomAnalysisTabs")) {
        // TAB 1: Side-by-side Multi-Site Trade-Study Matrix
        if (ImGui::BeginTabItem("1. Multi-Site Trade-Study Comparison Matrix")) {
            ImGui::TextColored(
                color_muted(),
                "Click any row to select that landing site as Primary Site A. Sorted by suitability or click column headers."
            );

            ImGuiTableFlags tflags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg
                                   | ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY
                                   | ImGuiTableFlags_HighlightHoveredColumn;

            if (ImGui::BeginTable("SiteComparisonTable", 11, tflags)) {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn("Candidate Landing Site", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("Coords (Lat, Lon)", ImGuiTableColumnFlags_WidthFixed, 120.0f);
                ImGui::TableSetupColumn("Elev (m)", ImGuiTableColumnFlags_WidthFixed, 68.0f);
                ImGui::TableSetupColumn("Sunlight %", ImGuiTableColumnFlags_WidthFixed, 95.0f);
                ImGui::TableSetupColumn("DTE Comm %", ImGuiTableColumnFlags_WidthFixed, 95.0f);
                ImGui::TableSetupColumn("Joint Ops %", ImGuiTableColumnFlags_WidthFixed, 95.0f);
                ImGui::TableSetupColumn("Mean Power", ImGuiTableColumnFlags_WidthFixed, 82.0f);
                ImGui::TableSetupColumn("Max Dark (hr)", ImGuiTableColumnFlags_WidthFixed, 92.0f);
                ImGui::TableSetupColumn("Min Bat SoC", ImGuiTableColumnFlags_WidthFixed, 86.0f);
                ImGui::TableSetupColumn("Golden Window", ImGuiTableColumnFlags_WidthFixed, 96.0f);
                ImGui::TableSetupColumn("Score", ImGuiTableColumnFlags_WidthFixed, 65.0f);
                ImGui::TableHeadersRow();

                for (int i = 0; i < static_cast<int>(summaries_.size()); ++i) {
                    const auto& s = summaries_[i];
                    ImGui::TableNextRow();

                    ImGui::TableSetColumnIndex(0);
                    const bool is_sel = (i == selected_site_idx_);
                    if (ImGui::Selectable(s.site_name.c_str(), is_sel, ImGuiSelectableFlags_SpanAllColumns)) {
                        selected_site_idx_ = i;
                        recompute_annual_sweep();
                    }

                    ImGui::TableSetColumnIndex(1);
                    ImGui::Text("%.2f°S, %.1f°E", std::abs(s.lat_deg), s.lon_deg);

                    ImGui::TableSetColumnIndex(2);
                    ImGui::Text("%.0f m", s.alt_m);

                    ImGui::TableSetColumnIndex(3);
                    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(0.88f, 0.68f, 0.14f, 0.85f));
                    ImGui::ProgressBar(static_cast<float>(s.sunlight_pct / 100.0), ImVec2(-1.0f, 16.0f),
                                       std::format("{:.1f}%", s.sunlight_pct).c_str());
                    ImGui::PopStyleColor();

                    ImGui::TableSetColumnIndex(4);
                    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(0.14f, 0.68f, 0.88f, 0.85f));
                    ImGui::ProgressBar(static_cast<float>(s.dte_comm_pct / 100.0), ImVec2(-1.0f, 16.0f),
                                       std::format("{:.1f}%", s.dte_comm_pct).c_str());
                    ImGui::PopStyleColor();

                    ImGui::TableSetColumnIndex(5);
                    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(0.18f, 0.78f, 0.46f, 0.88f));
                    ImGui::ProgressBar(static_cast<float>(s.joint_ops_pct / 100.0), ImVec2(-1.0f, 16.0f),
                                       std::format("{:.1f}%", s.joint_ops_pct).c_str());
                    ImGui::PopStyleColor();

                    ImGui::TableSetColumnIndex(6);
                    ImGui::Text("%.2f kW", s.mean_electric_power_kw);

                    ImGui::TableSetColumnIndex(7);
                    ImGui::TextColored(
                        (s.max_continuous_darkness_hours > 50.0) ? color_red() : color_green(),
                        "%.1f hrs", s.max_continuous_darkness_hours
                    );

                    ImGui::TableSetColumnIndex(8);
                    ImGui::TextColored(
                        s.battery_depleted ? color_red() : color_green(),
                        "%.0f%%", s.min_battery_soc_pct
                    );

                    ImGui::TableSetColumnIndex(9);
                    ImGui::Text("%.1f hrs", s.best_joint_window.duration_hours);

                    ImGui::TableSetColumnIndex(10);
                    ImGui::TextColored(color_gold(), "%.1f", s.composite_score);
                }
                ImGui::EndTable();
            }
            ImGui::EndTabItem();
        }

        // TAB 2: Synchronized Elevation, Power, and Battery Time-Series
        if (ImGui::BeginTabItem("2. Elevation, Solar Power & Battery Timeline")) {
            const auto& sum_a = summaries_[selected_site_idx_];
            const int n = static_cast<int>(sum_a.timeline.size());
            std::vector<double> days(n), sun_el(n), sun_hz(n), earth_el(n), earth_hz(n), pwr_kw(n), soc_pct(n);
            for (int i = 0; i < n; ++i) {
                const auto& r = sum_a.timeline[i];
                days[i] = r.elapsed_days;
                sun_el[i] = r.sun_el_deg;
                sun_hz[i] = r.sun_horizon_el_deg;
                earth_el[i] = r.earth_el_deg;
                earth_hz[i] = r.earth_horizon_el_deg;
                pwr_kw[i] = r.electric_power_kw;
                soc_pct[i] = r.battery_soc_pct;
            }

            const ImVec2 avail = ImGui::GetContentRegionAvail();
            const float half_w = avail.x * 0.50f - 6.0f;

            // Left Plot: Sun & Earth Elevation vs Local Terrain Horizon over Time
            if (ImPlot::BeginPlot("Sun & Earth Elevation vs. Local Horizon", ImVec2(half_w, avail.y - 6.0f))) {
                ImPlot::SetupAxes("Mission Elapsed Time (Earth Days)", "Elevation Angle (deg)");
                ImPlot::SetupAxesLimits(0.0, config_.duration_days, -8.0, 10.0, ImGuiCond_FirstUseEver);

                ImPlot::SetNextLineStyle(color_gold(), 2.2f);
                ImPlot::PlotLine("Sun Elevation", days.data(), sun_el.data(), n);

                ImPlot::SetNextLineStyle(ImVec4(0.85f, 0.55f, 0.20f, 0.75f), 1.4f);
                ImPlot::PlotLine("Terrain Horizon @ Sun Az", days.data(), sun_hz.data(), n);

                ImPlot::SetNextLineStyle(color_cyan(), 2.2f);
                ImPlot::PlotLine("Earth Elevation", days.data(), earth_el.data(), n);

                ImPlot::SetNextLineStyle(ImVec4(0.25f, 0.55f, 0.85f, 0.75f), 1.4f);
                ImPlot::PlotLine("Terrain Horizon @ Earth Az", days.data(), earth_hz.data(), n);

                // Draggable vertical cursor for current time step
                double cur_day = sum_a.timeline[std::clamp(current_step_idx_, 0, n - 1)].elapsed_days;
                if (ImPlot::DragLineX(0, &cur_day, ImVec4(1.0f, 1.0f, 1.0f, 0.85f), 1.5f)) {
                    const double step_d = config_.time_step_hours / 24.0;
                    current_step_idx_ = std::clamp(static_cast<int>( std::round(cur_day / step_d) ), 0, n - 1);
                }

                ImPlot::EndPlot();
            }

            ImGui::SameLine();

            // Right Plot: Solar Power Generation (kW) & Battery SoC (%)
            if (ImPlot::BeginPlot("Electrical Power (kW) & Battery State-of-Charge (%)", ImVec2(half_w, avail.y - 6.0f))) {
                ImPlot::SetupAxes("Mission Elapsed Time (Earth Days)", "Solar Power (kW)");
                ImPlot::SetupAxis(ImAxis_Y2, "Battery SoC (%)", ImPlotAxisFlags_AuxDefault);
                ImPlot::SetupAxesLimits(0.0, config_.duration_days, 0.0, 3.5, ImGuiCond_FirstUseEver);
                ImPlot::SetupAxisLimits(ImAxis_Y2, 0.0, 105.0, ImGuiCond_FirstUseEver);

                ImPlot::SetAxes(ImAxis_X1, ImAxis_Y1);
                ImPlot::SetNextFillStyle(ImVec4(1.0f, 0.82f, 0.22f, 0.30f));
                ImPlot::PlotShaded("Solar Power (kW)", days.data(), pwr_kw.data(), n, 0.0);
                ImPlot::SetNextLineStyle(color_gold(), 2.0f);
                ImPlot::PlotLine("Solar Power (kW)", days.data(), pwr_kw.data(), n);

                ImPlot::SetAxes(ImAxis_X1, ImAxis_Y2);
                ImPlot::SetNextLineStyle(color_green(), 2.2f);
                ImPlot::PlotLine("Battery SoC (%)", days.data(), soc_pct.data(), n);

                ImPlot::EndPlot();
            }

            ImGui::EndTabItem();
        }

        // TAB 3: 12-Month Synodic Date Window Finder ("Compare Dates Quickly")
        if (ImGui::BeginTabItem("3. 12-Month Date Window Comparison (Seasonal Planner)")) {
            const auto& active_site = dem_.sites()[selected_site_idx_];
            ImGui::TextColored(
                color_gold(),
                "12-Cycle Synodic Date Sweep for '%s' — Click 'Jump to Window' on any lunar month to load that epoch:",
                active_site.name.c_str()
            );

            ImGuiTableFlags tflags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY;
            if (ImGui::BeginTable("AnnualSweepTable", 7, tflags)) {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn("Synodic Lunar Cycle");
                ImGui::TableSetupColumn("Start Date (UTC)");
                ImGui::TableSetupColumn("Solar Illumination %");
                ImGui::TableSetupColumn("Earth DTE Comm %");
                ImGui::TableSetupColumn("Joint Ops (Sun+DTE) %");
                ImGui::TableSetupColumn("Max Darkness (hrs)");
                ImGui::TableSetupColumn("Action");
                ImGui::TableHeadersRow();

                for (std::size_t w = 0; w < annual_sweep_.size(); ++w) {
                    const auto& c = annual_sweep_[w];
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::Text("%s", c.label.c_str());

                    ImGui::TableSetColumnIndex(1);
                    ImGui::Text("%s", c.start_utc.to_iso_string().c_str());

                    ImGui::TableSetColumnIndex(2);
                    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(0.88f, 0.68f, 0.14f, 0.85f));
                    ImGui::ProgressBar(static_cast<float>(c.sunlight_pct / 100.0), ImVec2(-1.0f, 15.0f),
                                       std::format("{:.1f}%", c.sunlight_pct).c_str());
                    ImGui::PopStyleColor();

                    ImGui::TableSetColumnIndex(3);
                    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(0.14f, 0.68f, 0.88f, 0.85f));
                    ImGui::ProgressBar(static_cast<float>(c.dte_comm_pct / 100.0), ImVec2(-1.0f, 15.0f),
                                       std::format("{:.1f}%", c.dte_comm_pct).c_str());
                    ImGui::PopStyleColor();

                    ImGui::TableSetColumnIndex(4);
                    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(0.18f, 0.78f, 0.46f, 0.85f));
                    ImGui::ProgressBar(static_cast<float>(c.joint_ops_pct / 100.0), ImVec2(-1.0f, 15.0f),
                                       std::format("{:.1f}%", c.joint_ops_pct).c_str());
                    ImGui::PopStyleColor();

                    ImGui::TableSetColumnIndex(5);
                    ImGui::Text("%.1f hrs", c.max_darkness_hours);

                    ImGui::TableSetColumnIndex(6);
                    ImGui::PushID(static_cast<int>(w));
                    if (ImGui::SmallButton("Load Window")) {
                        config_.start_jd = c.start_utc.to_julian_date();
                        std::snprintf(
                            date_input_buf_, sizeof(date_input_buf_),
                            "%04d-%02d-%02d %02d:%02d",
                            c.start_utc.year, c.start_utc.month, c.start_utc.day,
                            c.start_utc.hour, c.start_utc.minute
                        );
                        recompute_all();
                    }
                    ImGui::PopID();
                }

                ImGui::EndTable();
            }

            ImGui::EndTabItem();
        }

        // TAB 4: EVA / Rover Traverse Path Planner (Science & Engineering Co-Optimization)
        if (ImGui::BeginTabItem("4. EVA / Rover Traverse Path Planner (Rim-to-PSR Sortie)")) {
            // Top controls row
            if (ImGui::SmallButton("Preset 1: Safe Ridge-Crest EVA Sortie")) {
                load_preset_traverse(0);
                recompute_traverse();
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Preset 2: Steep PSR Crater Wall Hazard Sortie")) {
                load_preset_traverse(1);
                recompute_traverse();
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Pop Last WP") && traverse_waypoints_.size() > 1) {
                traverse_waypoints_.pop_back();
                recompute_traverse();
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Clear & Start at Active Site")) {
                traverse_waypoints_.clear();
                const auto& act = dem_.sites()[selected_site_idx_];
                auto [ax, ay] = terrain::SouthPoleDEM::latlon_to_xy_km(act.coord.lat_deg, act.coord.lon_deg);
                traverse_waypoints_.push_back(mission::TraverseWaypoint{
                    .label = std::format("WP1: {} Base", act.name),
                    .x_km = ax,
                    .y_km = ay,
                    .lat_deg = act.coord.lat_deg,
                    .lon_deg = act.coord.lon_deg,
                    .elev_m = act.coord.alt_m,
                    .science_stop_hours = 0.0
                });
                recompute_traverse();
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Export Traverse CSV")) {
                auto r = mission::MissionAnalyzer::export_traverse_csv(
                    traverse_result_, traverse_waypoints_, "eva_rover_traverse.csv"
                );
                status_banner_msg_ = r.has_value()
                    ? "Exported EVA / Rover traverse profile to 'eva_rover_traverse.csv'!"
                    : r.error();
                status_is_error_ = !r.has_value();
            }

            // Rover parameters row
            bool changed = false;
            float spd = static_cast<float>(traverse_cfg_.rover_speed_kmh);
            ImGui::SetNextItemWidth(100.0f);
            if (ImGui::SliderFloat("Speed", &spd, 0.4f, 5.0f, "%.1f km/h")) {
                traverse_cfg_.rover_speed_kmh = static_cast<double>(spd);
                changed = true;
            }
            ImGui::SameLine();
            float rbat = static_cast<float>(traverse_cfg_.rover_battery_kwh);
            ImGui::SetNextItemWidth(100.0f);
            if (ImGui::SliderFloat("Rover Bat", &rbat, 2.0f, 25.0f, "%.1f kWh")) {
                traverse_cfg_.rover_battery_kwh = static_cast<double>(rbat);
                changed = true;
            }
            ImGui::SameLine();
            float rarea = static_cast<float>(traverse_cfg_.rover_solar_area_m2);
            ImGui::SetNextItemWidth(100.0f);
            if (ImGui::SliderFloat("Rover Solar", &rarea, 0.5f, 8.0f, "%.1f m²")) {
                traverse_cfg_.rover_solar_area_m2 = static_cast<double>(rarea);
                changed = true;
            }
            ImGui::SameLine();
            float mslope = static_cast<float>(traverse_cfg_.max_safe_slope_deg);
            ImGui::SetNextItemWidth(100.0f);
            if (ImGui::SliderFloat("Max Slope", &mslope, 8.0f, 25.0f, "%.0f°")) {
                traverse_cfg_.max_safe_slope_deg = static_cast<double>(mslope);
                changed = true;
            }
            if (changed) {
                recompute_traverse();
            }

            ImGui::SameLine(0.0f, 16.0f);
            ImGui::TextColored(
                traverse_result_.mission_feasible ? color_green() : color_red(),
                "[%.2f km | %.1f hrs] %s",
                traverse_result_.total_distance_km,
                traverse_result_.total_duration_hours,
                traverse_result_.verdict_summary.c_str()
            );

            // Dual Synchronized Traverse Plots
            const int ns = static_cast<int>(traverse_result_.samples.size());
            if (ns > 1) {
                std::vector<double> dist(ns), hrs(ns), elev(ns), slope(ns), soc(ns), spwr(ns), draw(ns);
                std::vector<double> max_slope_line(ns, traverse_cfg_.max_safe_slope_deg);
                for (int i = 0; i < ns; ++i) {
                    const auto& s = traverse_result_.samples[i];
                    dist[i] = s.distance_km;
                    hrs[i] = s.elapsed_hours;
                    elev[i] = s.elev_m;
                    slope[i] = s.slope_deg;
                    soc[i] = s.battery_soc_pct;
                    spwr[i] = s.solar_power_kw;
                    draw[i] = s.power_draw_kw;
                }

                const ImVec2 avail = ImGui::GetContentRegionAvail();
                const float half_w = avail.x * 0.50f - 6.0f;

                if (ImPlot::BeginPlot("Traverse LOLA Elevation (m) & Terrain Slope (°)", ImVec2(half_w, avail.y - 4.0f))) {
                    ImPlot::SetupAxes("Traverse Distance (km)", "LOLA Elevation (m)");
                    ImPlot::SetupAxis(ImAxis_Y2, "Slope Angle (deg)", ImPlotAxisFlags_AuxDefault);
                    ImPlot::SetupAxesLimits(0.0, std::max(1.0, traverse_result_.total_distance_km), -500.0, 2500.0, ImGuiCond_Always);
                    ImPlot::SetupAxisLimits(ImAxis_Y2, 0.0, 25.0, ImGuiCond_Always);

                    ImPlot::SetAxes(ImAxis_X1, ImAxis_Y1);
                    ImPlot::SetNextLineStyle(color_cyan(), 2.2f);
                    ImPlot::PlotLine("LOLA Elevation (m)", dist.data(), elev.data(), ns);

                    ImPlot::SetAxes(ImAxis_X1, ImAxis_Y2);
                    ImPlot::SetNextLineStyle(color_orange(), 2.0f);
                    ImPlot::PlotLine("Terrain Slope (°)", dist.data(), slope.data(), ns);

                    ImPlot::SetNextLineStyle(color_red(), 1.2f);
                    ImPlot::PlotLine("Max Safe Slope Limit", dist.data(), max_slope_line.data(), ns);

                    ImPlot::EndPlot();
                }

                ImGui::SameLine();

                if (ImPlot::BeginPlot("Rover Battery SoC (%), Solar Charge & Power Draw (kW)", ImVec2(half_w, avail.y - 4.0f))) {
                    ImPlot::SetupAxes("Sortie Elapsed Time (Hours)", "Power (kW)");
                    ImPlot::SetupAxis(ImAxis_Y2, "Rover Battery SoC (%)", ImPlotAxisFlags_AuxDefault);
                    ImPlot::SetupAxesLimits(0.0, std::max(1.0, traverse_result_.total_duration_hours), 0.0, 2.0, ImGuiCond_Always);
                    ImPlot::SetupAxisLimits(ImAxis_Y2, 0.0, 105.0, ImGuiCond_Always);

                    ImPlot::SetAxes(ImAxis_X1, ImAxis_Y1);
                    ImPlot::SetNextFillStyle(ImVec4(1.0f, 0.82f, 0.22f, 0.28f));
                    ImPlot::PlotShaded("Rover Solar Power (kW)", hrs.data(), spwr.data(), ns, 0.0);
                    ImPlot::SetNextLineStyle(color_gold(), 2.0f);
                    ImPlot::PlotLine("Rover Solar Power (kW)", hrs.data(), spwr.data(), ns);

                    ImPlot::SetNextLineStyle(color_red(), 1.8f);
                    ImPlot::PlotLine("Rover Load + Climb + Drill (kW)", hrs.data(), draw.data(), ns);

                    ImPlot::SetAxes(ImAxis_X1, ImAxis_Y2);
                    ImPlot::SetNextLineStyle(color_green(), 2.4f);
                    ImPlot::PlotLine("Rover Battery SoC (%)", hrs.data(), soc.data(), ns);

                    ImPlot::EndPlot();
                }
            }

            ImGui::EndTabItem();
        }

        // TAB 5: Multi-Crater Powered Descent & Touchdown Simulator
        if (ImGui::BeginTabItem("5. Crater Powered Descent & Landing Sim")) {
            if (!crater_targets_.empty()) {
                ImGui::SetNextItemWidth(340.0f);
                if (ImGui::BeginCombo("Target Crater", crater_targets_[selected_crater_idx_].name.c_str())) {
                    for (int i = 0; i < static_cast<int>(crater_targets_.size()); ++i) {
                        const bool is_sel = (i == selected_crater_idx_);
                        const std::string lbl = std::format(
                            "{} [{} | {:.0f} m]",
                            crater_targets_[i].name, crater_targets_[i].zone_type, crater_targets_[i].elev_m
                        );
                        if (ImGui::Selectable(lbl.c_str(), is_sel)) {
                            selected_crater_idx_ = i;
                            recompute_crater_landing();
                            camera_.target_x_km = static_cast<float>(crater_targets_[i].x_km);
                            camera_.target_y_km = static_cast<float>(crater_targets_[i].y_km);
                        }
                        if (is_sel) ImGui::SetItemDefaultFocus();
                    }
                    ImGui::EndCombo();
                }

                ImGui::SameLine();
                if (ImGui::Button("Auto-Optimize Safe Corridor")) {
                    descent_cfg_.approach_azimuth_deg = crater_landing_result_.optimal_azimuth_deg;
                    recompute_crater_landing();
                    descent_cfg_.approach_glide_angle_deg = std::clamp(
                        std::max(14.0, crater_landing_result_.min_required_glide_angle_deg + 1.5),
                        8.0, 32.0
                    );
                    recompute_crater_landing();
                    camera_.target_x_km = static_cast<float>(crater_landing_result_.target.x_km);
                    camera_.target_y_km = static_cast<float>(crater_landing_result_.target.y_km);
                    status_banner_msg_ = std::format(
                        "Optimized approach corridor for {}: Azimuth {:.0f}°, Glide Slope {:.1f}° (Rim Clearance +{:.0f} m)",
                        crater_landing_result_.target.name,
                        descent_cfg_.approach_azimuth_deg,
                        descent_cfg_.approach_glide_angle_deg,
                        crater_landing_result_.min_rim_clearance_m
                    );
                    status_is_error_ = false;
                }

                ImGui::SameLine();
                if (ImGui::Button("Center 3D Camera")) {
                    camera_.target_x_km = static_cast<float>(crater_landing_result_.target.x_km);
                    camera_.target_y_km = static_cast<float>(crater_landing_result_.target.y_km);
                    camera_.distance_km = 95.0f;
                }

                ImGui::SameLine();
                if (ImGui::Button("Export Crater CSVs")) {
                    recompute_all_crater_landings();
                    auto r1 = mission::MissionAnalyzer::export_crater_landing_csv(
                        crater_landing_result_, "active_crater_descent_profile.csv"
                    );
                    auto r2 = mission::MissionAnalyzer::export_crater_comparison_csv(
                        all_crater_results_, "crater_landing_comparison.csv"
                    );
                    status_banner_msg_ = (r1.has_value() && r2.has_value())
                        ? "Exported active_crater_descent_profile.csv and crater_landing_comparison.csv"
                        : "Error exporting crater landing CSV files";
                    status_is_error_ = !(r1.has_value() && r2.has_value());
                }

                ImGui::SameLine();
                ImGui::Checkbox("3D Descent Arc", &show_descent_on_3d_);

                // Parameter sliders row
                bool d_changed = false;
                float az_f = static_cast<float>(descent_cfg_.approach_azimuth_deg);
                float gl_f = static_cast<float>(descent_cfg_.approach_glide_angle_deg);
                float mass_f = static_cast<float>(descent_cfg_.wet_mass_kg);
                float isp_f = static_cast<float>(descent_cfg_.isp_s);

                ImGui::SetNextItemWidth(135.0f);
                if (ImGui::SliderFloat("Approach Az (°)", &az_f, 0.0f, 359.0f, "%.0f°")) {
                    descent_cfg_.approach_azimuth_deg = az_f;
                    d_changed = true;
                }
                ImGui::SameLine();
                ImGui::SetNextItemWidth(135.0f);
                if (ImGui::SliderFloat("Glide Angle (°)", &gl_f, 6.0f, 35.0f, "%.1f°")) {
                    descent_cfg_.approach_glide_angle_deg = gl_f;
                    d_changed = true;
                }
                ImGui::SameLine();
                ImGui::SetNextItemWidth(125.0f);
                if (ImGui::SliderFloat("Wet Mass (kg)", &mass_f, 8000.0f, 30000.0f, "%.0f")) {
                    descent_cfg_.wet_mass_kg = mass_f;
                    d_changed = true;
                }
                ImGui::SameLine();
                ImGui::SetNextItemWidth(110.0f);
                if (ImGui::SliderFloat("Isp (s)", &isp_f, 290.0f, 450.0f, "%.0f s")) {
                    descent_cfg_.isp_s = isp_f;
                    d_changed = true;
                }
                if (d_changed) {
                    recompute_crater_landing();
                }

                // Verdict & GNC sensor mode banner
                ImGui::SameLine();
                ImGui::TextColored(
                    crater_landing_result_.landing_feasible ? color_green() : color_red(),
                    "%s", crater_landing_result_.verdict_summary.c_str()
                );

                ImGui::TextColored(
                    color_muted(),
                    "Crater: %s (Ø %.1f km, Depth %.1f km) | GNC Sensor Mode: %s | Optimal Azimuth: %.0f° | Min Glide Angle for Rim: %.1f°",
                    crater_landing_result_.target.crater_name.c_str(),
                    crater_landing_result_.target.crater_diameter_km,
                    crater_landing_result_.target.crater_depth_km,
                    crater_landing_result_.nav_sensor_mode.c_str(),
                    crater_landing_result_.optimal_azimuth_deg,
                    crater_landing_result_.min_required_glide_angle_deg
                );

                // Dual Plots: Approach Terrain Cross-Section vs Spacecraft Trajectory & 360-deg Crater Rim Clearance Profile
                const int nt = static_cast<int>(crater_landing_result_.trajectory.size());
                if (nt > 1) {
                    std::vector<double> dr_km(nt), sc_el(nt), tr_el(nt), safe_el(nt);
                    double min_y = 1e9, max_y = -1e9;
                    for (int i = 0; i < nt; ++i) {
                        const auto& s = crater_landing_result_.trajectory[i];
                        dr_km[i] = s.downrange_km;
                        sc_el[i] = s.spacecraft_elev_m;
                        tr_el[i] = s.terrain_elev_m;
                        safe_el[i] = s.terrain_elev_m + descent_cfg_.min_safe_clearance_m;
                        if (s.downrange_km <= 45.0) {
                            min_y = std::min({min_y, s.terrain_elev_m - 400.0, s.spacecraft_elev_m - 400.0});
                            max_y = std::max({max_y, s.terrain_elev_m + 600.0, s.spacecraft_elev_m + 600.0});
                        }
                    }

                    const ImVec2 avail = ImGui::GetContentRegionAvail();
                    const float half_w = avail.x * 0.52f - 6.0f;

                    if (ImPlot::BeginPlot("Crater Wall Cross-Section vs. Powered Descent Glide Path (Final 45 km)", ImVec2(half_w, avail.y - 4.0f))) {
                        ImPlot::SetupAxes("Downrange Distance to Crater Pad (km)", "Elevation rel. 1737.4 km Sphere (m)");
                        ImPlot::SetupAxesLimits(0.0, 45.0, min_y, std::min(12000.0, max_y), ImGuiCond_Always);

                        ImPlot::SetNextFillStyle(ImVec4(0.32f, 0.38f, 0.48f, 0.45f));
                        ImPlot::PlotShaded("LOLA Crater Rim & Floor Terrain (m)", dr_km.data(), tr_el.data(), nt, -5000.0);
                        ImPlot::SetNextLineStyle(color_muted(), 2.0f);
                        ImPlot::PlotLine("LOLA Crater Rim & Floor Terrain (m)", dr_km.data(), tr_el.data(), nt);

                        ImPlot::SetNextLineStyle(color_red(), 1.3f);
                        ImPlot::PlotLine("Min Safe Rim Clearance (+150 m)", dr_km.data(), safe_el.data(), nt);

                        ImPlot::SetNextLineStyle(
                            crater_landing_result_.rim_clearance_ok ? color_green() : color_red(),
                            2.8f
                        );
                        ImPlot::PlotLine("Spacecraft Descent Trajectory (m)", dr_km.data(), sc_el.data(), nt);

                        ImPlot::EndPlot();
                    }

                    ImGui::SameLine();

                    // Right side: 360-deg Azimuth Rim Clearance Profile
                    std::array<double, 72> az_deg_arr{};
                    std::array<double, 72> min_limit_arr{};
                    for (int k = 0; k < 72; ++k) {
                        az_deg_arr[k] = static_cast<double>(k * 5);
                        min_limit_arr[k] = descent_cfg_.min_safe_clearance_m;
                    }

                    if (ImPlot::BeginPlot("360° Crater Rim Clearance Corridor Scan (Min Clearance vs. Approach Azimuth)", ImVec2(avail.x - half_w - 8.0f, avail.y - 4.0f))) {
                        ImPlot::SetupAxes("Approach Azimuth around Crater (0°..360°)", "Min Rim Clearance (m)");
                        ImPlot::SetupAxesLimits(0.0, 355.0, -2500.0, 4500.0, ImGuiCond_Always);

                        ImPlot::SetNextFillStyle(ImVec4(0.18f, 0.82f, 0.96f, 0.22f));
                        ImPlot::PlotShaded(
                            "Min Terrain Clearance (m)",
                            az_deg_arr.data(),
                            crater_landing_result_.azimuth_clearance_profile_m.data(),
                            72, 0.0
                        );
                        ImPlot::SetNextLineStyle(color_cyan(), 2.2f);
                        ImPlot::PlotLine(
                            "Min Terrain Clearance (m)",
                            az_deg_arr.data(),
                            crater_landing_result_.azimuth_clearance_profile_m.data(),
                            72
                        );

                        ImPlot::SetNextLineStyle(color_red(), 1.5f);
                        ImPlot::PlotLine("Safe Clearance Threshold (+150 m)", az_deg_arr.data(), min_limit_arr.data(), 72);

                        // Mark current selected azimuth
                        const double cur_az_x[1] = {crater_landing_result_.approach_azimuth_deg};
                        const double cur_az_y[1] = {crater_landing_result_.min_rim_clearance_m};
                        ImPlot::SetNextMarkerStyle(ImPlotMarker_Diamond, 8.0f, color_gold(), 2.0f, color_gold());
                        ImPlot::PlotScatter("Selected Azimuth", cur_az_x, cur_az_y, 1);

                        ImPlot::EndPlot();
                    }
                }
            }
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    ImGui::End();
}

} // namespace lunar::ui
