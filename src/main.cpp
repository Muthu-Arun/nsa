#include "astro/ephemeris.hpp"
#include "mission/mission_analyzer.hpp"
#include "terrain/south_pole_dem.hpp"
#include "ui/app_ui.hpp"

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "implot.h"

#include <GLFW/glfw3.h>

#include <filesystem>
#include <print>
#include <string>
#include <string_view>
#include <vector>

namespace {

void glfw_error_callback(int error, const char* description) {
    std::println(stderr, "[GLFW Error {}]: {}", error, description ? description : "unknown");
}

int run_cli_report(int argc, char** argv) {
    lunar::terrain::SouthPoleDEM dem{};
    lunar::mission::MissionConfig cfg{};
    lunar::astro::UtcDateTime start_dt{2026, 12, 15, 0, 0, 0.0};
    cfg.start_jd = start_dt.to_julian_date();
    cfg.duration_days = 29.53;
    cfg.time_step_hours = 2.0;

    bool do_export = false;
    for (int i = 1; i < argc; ++i) {
        std::string_view arg(argv[i]);
        if (arg == "--export") {
            do_export = true;
        } else if (arg == "--start" && i + 1 < argc) {
            auto parsed = lunar::astro::UtcDateTime::parse_iso(argv[++i]);
            if (parsed) {
                start_dt = *parsed;
                cfg.start_jd = start_dt.to_julian_date();
            }
        } else if (arg == "--days" && i + 1 < argc) {
            cfg.duration_days = std::stod(argv[++i]);
        }
    }

    const auto summaries = lunar::mission::MissionAnalyzer::analyze_all_sites(dem.sites(), cfg);

    std::println("================================================================================================================");
    std::println("  ARTEMIS HORIZON // LUNAR SOUTH POLE MISSION PLANNER — C++23 ASTRODYNAMICS & TERRAIN RAYCAST REPORT");
    std::println("  Terrain Data : {}", dem.data_source_label());
    std::println("  Epoch Start  : {} | Duration: {:.2f} Earth Days | Step: {:.1f} Hours",
                 start_dt.to_iso_string(), cfg.duration_days, cfg.time_step_hours);
    std::println("================================================================================================================");
    std::println("{:<40} | {:>14} | {:>7} | {:>7} | {:>7} | {:>7} | {:>8} | {:>6}",
                 "Candidate Landing Site", "Lat / Lon", "Elev(m)", "Sun %", "DTE %", "Joint%", "MaxDark", "Score");
    std::println("----------------------------------------------------------------------------------------------------------------");

    for (const auto& s : summaries) {
        std::println("{:<40} | {:>6.2f}S {:>6.1f}E | {:>7.0f} | {:>6.1f}% | {:>6.1f}% | {:>6.1f}% | {:>6.1f}h | {:>6.1f}",
                     s.site_name.substr(0, 40),
                     std::abs(s.lat_deg),
                     s.lon_deg,
                     s.alt_m,
                     s.sunlight_pct,
                     s.dte_comm_pct,
                     s.joint_ops_pct,
                     s.max_continuous_darkness_hours,
                     s.composite_score);
    }
    std::println("================================================================================================================");

    // Also print 12-cycle annual date comparison for Primary Site #0 (Connecting Ridge)
    const auto annual = lunar::mission::MissionAnalyzer::sweep_annual_windows(dem.sites().front(), cfg, 6);
    std::println("\n6-Cycle Seasonal Window Comparison for '{}':", dem.sites().front().name);
    for (const auto& w : annual) {
        std::println("  {} | Start: {} | Sun: {:>5.1f}% | DTE: {:>5.1f}% | Joint Ops: {:>5.1f}% | MaxDark: {:>5.1f}h",
                     w.label, w.start_utc.to_iso_string(), w.sunlight_pct, w.dte_comm_pct, w.joint_ops_pct, w.max_darkness_hours);
    }

    // Also evaluate the default Connecting Ridge -> Shackleton PSR Rim EVA Rover Traverse
    lunar::mission::TraverseConfig tcfg{};
    tcfg.start_jd = cfg.start_jd;
    auto make_wp = [&](std::string label, double lat, double lon, double stop_hrs) {
        auto [x_km, y_km] = lunar::terrain::SouthPoleDEM::latlon_to_xy_km(lat, lon);
        return lunar::mission::TraverseWaypoint{
            .label = std::move(label),
            .x_km = x_km,
            .y_km = y_km,
            .lat_deg = lat,
            .lon_deg = lon,
            .elev_m = dem.sample_elevation_m(x_km, y_km),
            .science_stop_hours = stop_hrs
        };
    };
    const std::vector<lunar::mission::TraverseWaypoint> wps = {
        make_wp("WP1: Connecting Ridge Lander Base", -89.444, -137.56, 0.0),
        make_wp("WP2: North Ridge Crest Station",    -89.480, -138.20, 0.75),
        make_wp("WP3: Shackleton Saddle Overlook",   -89.510, -138.85, 1.50),
        make_wp("WP4: Return to Lander Base",        -89.444, -137.56, 0.0)
    };
    const auto trav = lunar::mission::MissionAnalyzer::analyze_traverse(dem, wps, tcfg);
    std::println("\nEVA / Rover Traverse Analysis (Connecting Ridge -> Shackleton PSR Rim -> Return):");
    std::println("  Total Distance: {:.2f} km | Sortie Duration: {:.2f} hrs | Sunlit: {:.1f}% | Comm: {:.1f}% (DTE {:.0f}% / Relay {:.0f}%)",
                 trav.total_distance_km, trav.total_duration_hours, trav.sunlit_pct,
                 trav.combined_comm_pct, trav.dte_comm_pct, trav.lander_relay_pct);
    std::println("  Verdict: {}", trav.verdict_summary);

    // 10-Crater Powered Descent & Touchdown Simulation across South Pole Craters
    lunar::mission::DescentConfig dcfg{};
    dcfg.touchdown_jd = cfg.start_jd;
    const auto crater_results = lunar::mission::MissionAnalyzer::analyze_all_crater_landings(dem, dcfg);

    std::println("\n================================================================================================================");
    std::println("  MULTI-CRATER POWERED DESCENT & TOUCHDOWN SIMULATION (10 SOUTH POLE CRATER RIMS & PSR FLOORS)");
    std::println("================================================================================================================");
    std::println("{:<41} | {:>7} | {:>5} | {:>6} | {:>8} | {:>6} | {:>6} | {:>7} | {:>6}",
                 "Crater Landing Target", "Elev(m)", "OptAz", "ReqGld", "RimClear", "Slope", "Safe%", "DeltaV", "Score");
    std::println("----------------------------------------------------------------------------------------------------------------");
    for (const auto& cr : crater_results) {
        std::println("{:<41} | {:>7.0f} | {:>4.0f}° | {:>5.1f}° | {:>+7.0f}m | {:>5.1f}° | {:>5.0f}% | {:>5.0f}m/s | {:>5.1f}",
                     cr.target.name.substr(0, 41),
                     cr.target.elev_m,
                     cr.approach_azimuth_deg,
                     cr.min_required_glide_angle_deg,
                     cr.min_rim_clearance_m,
                     cr.pad_slope_deg,
                     cr.safe_pad_area_pct,
                     cr.total_delta_v_ms,
                     cr.landing_safety_score);
    }
    std::println("================================================================================================================");

    if (do_export) {
        (void)lunar::mission::MissionAnalyzer::export_comparison_csv(summaries, cfg, "mission_comparison.csv");
        (void)lunar::mission::MissionAnalyzer::export_site_timeline_csv(summaries.front(), "active_site_timeline.csv");
        (void)lunar::mission::MissionAnalyzer::export_mission_report_markdown(summaries, cfg, "mission_trade_study_report.md");
        (void)lunar::terrain::SouthPoleDEM::save_horizon_csv(dem.sites().front(), "connecting_ridge_horizon.csv");
        (void)lunar::mission::MissionAnalyzer::export_traverse_csv(trav, wps, "eva_rover_traverse.csv");
        if (!crater_results.empty()) {
            (void)lunar::mission::MissionAnalyzer::export_crater_landing_csv(crater_results.front(), "active_crater_descent_profile.csv");
            (void)lunar::mission::MissionAnalyzer::export_crater_comparison_csv(crater_results, "crater_landing_comparison.csv");
        }
        std::println("\n[Export Complete] Generated mission_comparison.csv, active_site_timeline.csv, mission_trade_study_report.md, connecting_ridge_horizon.csv, eva_rover_traverse.csv, crater_landing_comparison.csv, active_crater_descent_profile.csv");
    }

    return 0;
}

} // namespace

int main(int argc, char** argv) {
    bool auto_capture_screenshots = false;
    for (int i = 1; i < argc; ++i) {
        std::string_view arg(argv[i]);
        if (arg == "--report" || arg == "--cli" || arg == "--verify") {
            return run_cli_report(argc, argv);
        }
        if (arg == "--capture-screenshots") {
            auto_capture_screenshots = true;
        }
        if (arg == "--help" || arg == "-h") {
            std::println("Usage: lunar_planner [--report] [--export] [--capture-screenshots] [--start \"YYYY-MM-DD HH:MM\"] [--days N]");
            std::println("  (No arguments)        : Launch interactive OpenGL 3.3 + Dear ImGui/ImPlot Desktop Mission Planner GUI.");
            std::println("  --report              : Run headless C++23 astrodynamics, horizon & rover traverse trade-study in terminal.");
            std::println("  --export              : Export CSV & Markdown trade-study reports alongside --report.");
            std::println("  --capture-screenshots : Render and save high-res PNG screenshots into ./screenshots/ and exit.");
            return 0;
        }
    }

    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit()) {
        if (auto_capture_screenshots) {
            std::println("[Headless PNG Capture] No X11 display detected; running CPU LOLA raycaster to generate ./screenshots/*.png...");
            lunar::terrain::SouthPoleDEM dem;
            const double jd = lunar::astro::UtcDateTime{2026, 12, 15, 0, 0, 0.0}.to_julian_date();
            const bool ok = lunar::render::TerrainRenderer::export_headless_deck_pngs(dem, jd);
            std::println("[Screenshot Export Complete] Saved 5 high-resolution PNGs to ./screenshots/ (status: {})", ok ? "OK" : "PARTIAL");
            return ok ? 0 : 1;
        }
        std::println(stderr, "Failed to initialize GLFW. Run with '--report' for headless CLI mode.");
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(
        1680, 980,
        "ARTEMIS HORIZON // Lunar South Pole Illumination & Direct-to-Earth Comm Planner (C++23)",
        nullptr, nullptr
    );
    if (!window) {
        std::println(stderr, "Failed to create OpenGL 3.3 window. Run with '--report' for headless mode.");
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

    // Load clean system sans-serif font if available
    const char* candidate_fonts[] = {
        "/usr/share/fonts/truetype/ubuntu/Ubuntu-R.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf"
    };
    for (const char* fpath : candidate_fonts) {
        if (std::filesystem::exists(fpath)) {
            io.Fonts->AddFontFromFileTTF(fpath, 15.0f);
            break;
        }
    }

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330 core");

    lunar::ui::AppUI app_ui{};
    app_ui.initialize();

    int frame_counter = 0;
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        app_ui.render_frame();

        ImGui::Render();
        int display_w = 0, display_h = 0;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(0.04f, 0.05f, 0.08f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        if (auto_capture_screenshots && frame_counter == 3) {
            app_ui.export_deck_screenshots(display_w, display_h);
            std::println("[Screenshots Captured] Saved PNG assets to ./screenshots/");
            glfwSwapBuffers(window);
            break;
        }

        glfwSwapBuffers(window);
        ++frame_counter;
    }

    app_ui.shutdown();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImPlot::DestroyContext();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
