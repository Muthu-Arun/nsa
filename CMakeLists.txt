cmake_minimum_required(VERSION 3.24)

# Prefer clang++-20 / clang-20 if available and not explicitly overridden
if(NOT CMAKE_CXX_COMPILER AND EXISTS "/usr/bin/clang++-20")
    set(CMAKE_C_COMPILER "/usr/bin/clang-20")
    set(CMAKE_CXX_COMPILER "/usr/bin/clang++-20")
endif()

project(ArtemisHorizonPlanner
    VERSION 1.0.0
    DESCRIPTION "Lunar South Pole Illumination & Direct-to-Earth Communication Mission Planner"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(OpenGL REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(GLFW REQUIRED IMPORTED_TARGET glfw3)
find_package(Threads REQUIRED)

include(FetchContent)

# Fetch Dear ImGui (docking branch for multi-viewport / dockspace aerospace UI)
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        v1.91.5-docking
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(imgui)

# Fetch ImPlot for scientific horizon, polar, and timeline plotting
FetchContent_Declare(
    implot
    GIT_REPOSITORY https://github.com/epezent/implot.git
    GIT_TAG        v0.16
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(implot)

# Build ImGui + ImPlot static library
add_library(imgui_lib STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    ${implot_SOURCE_DIR}/implot.cpp
    ${implot_SOURCE_DIR}/implot_items.cpp
)

target_include_directories(imgui_lib SYSTEM PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
    ${implot_SOURCE_DIR}
)

target_link_libraries(imgui_lib PUBLIC
    PkgConfig::GLFW
    OpenGL::GL
)

# Core application library (shared between GUI executable and CLI/tests)
add_library(lunar_core STATIC
    src/astro/ephemeris.cpp
    src/terrain/south_pole_dem.cpp
    src/mission/mission_analyzer.cpp
)

target_include_directories(lunar_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_options(lunar_core PRIVATE
    -Wall -Wextra -Wpedantic -O3
)

target_link_libraries(lunar_core PUBLIC
    Threads::Threads
)

# Main executable (supports both OpenGL GUI and --report / --export headless CLI)
add_executable(lunar_planner
    src/main.cpp
    src/render/terrain_renderer.cpp
    src/ui/app_ui.cpp
)

target_compile_options(lunar_planner PRIVATE
    -Wall -Wextra -Wpedantic -O3
)

target_link_libraries(lunar_planner PRIVATE
    lunar_core
    imgui_lib
    PkgConfig::GLFW
    OpenGL::GL
)
