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

    if (do_export) {
        (void)lunar::mission::MissionAnalyzer::export_comparison_csv(summaries, cfg, "mission_comparison.csv");
        (void)lunar::mission::MissionAnalyzer::export_site_timeline_csv(summaries.front(), "active_site_timeline.csv");
        (void)lunar::mission::MissionAnalyzer::export_mission_report_markdown(summaries, cfg, "mission_trade_study_report.md");
        (void)lunar::terrain::SouthPoleDEM::save_horizon_csv(dem.sites().front(), "connecting_ridge_horizon.csv");
        std::println("\n[Export Complete] Generated mission_comparison.csv, active_site_timeline.csv, mission_trade_study_report.md, connecting_ridge_horizon.csv");
    }

    return 0;
}

} // namespace

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        std::string_view arg(argv[i]);
        if (arg == "--report" || arg == "--cli" || arg == "--verify") {
            return run_cli_report(argc, argv);
        }
        if (arg == "--help" || arg == "-h") {
            std::println("Usage: lunar_planner [--report] [--export] [--start \"YYYY-MM-DD HH:MM\"] [--days N]");
            std::println("  (No arguments): Launch interactive OpenGL 3.3 + Dear ImGui/ImPlot Desktop Mission Planner GUI.");
            std::println("  --report      : Run headless C++23 astrodynamics & horizon trade-study in terminal.");
            std::println("  --export      : Export CSV & Markdown trade-study reports alongside --report.");
            return 0;
        }
    }

    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit()) {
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

        glfwSwapBuffers(window);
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
