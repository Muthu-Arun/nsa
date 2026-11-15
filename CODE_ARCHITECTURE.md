# Detailed Code Walkthrough (`ARTEMIS HORIZON`)

This guide walks through every module, class, struct, and function in the C++23 codebase.

---

## 1. Build System & Entry Point

### 1.1 [`CMakeLists.txt`](file:///home/arun/dev/nsa/CMakeLists.txt)
- **Compiler Selection ([Lines 4–7](file:///home/arun/dev/nsa/CMakeLists.txt#L4-L7)):** Automatically selects `/usr/bin/clang-20` and `/usr/bin/clang++-20` with `CMAKE_CXX_STANDARD 23`.
- **Dependencies ([Lines 17–38](file:///home/arun/dev/nsa/CMakeLists.txt#L17-L38)):** Finds system `OpenGL`, `glfw3` (via `PkgConfig`), and `Threads`, then uses CMake `FetchContent` to pull **Dear ImGui (`v1.91.5-docking`)** and **ImPlot (`v0.16`)** into a static library `imgui_lib`.
- **Targets ([Lines 60–91](file:///home/arun/dev/nsa/CMakeLists.txt#L60-L91)):**
  1. `lunar_core` (STATIC library): Contains the pure physics, terrain, and mission analysis modules (`ephemeris.cpp`, `south_pole_dem.cpp`, `mission_analyzer.cpp`) with zero GUI/OpenGL dependencies.
  2. `lunar_planner` (Executable): Links `lunar_core`, `imgui_lib`, `GLFW`, and `OpenGL::GL`, adding `terrain_renderer.cpp`, `app_ui.cpp`, and `main.cpp`.

### 1.2 [`src/main.cpp`](file:///home/arun/dev/nsa/src/main.cpp)
- **Dual-Mode Execution ([Lines 83–96](file:///home/arun/dev/nsa/src/main.cpp#L83-L96)):**
  - Parses command-line arguments first. If `--report`, `--cli`, or `--verify` is passed, it calls `run_cli_report()` ([Lines 23–79](file:///home/arun/dev/nsa/src/main.cpp#L23-L79)) and exits without opening an X11/Wayland window.
  - Otherwise, it initializes **GLFW** with an **OpenGL 3.3 Core Profile** context (`1680x980` window), initializes **Dear ImGui** (with docking enabled) and **ImPlot**, loads a system TrueType font (`Ubuntu-R.ttf` or `DejaVuSans.ttf`), and enters the 60 FPS render loop ([Lines 98–164](file:///home/arun/dev/nsa/src/main.cpp#L98-L164)).

---

## 2. Astrodynamics & Ephemeris Module (`lunar::astro`)

**Files:** [`src/astro/ephemeris.hpp`](file:///home/arun/dev/nsa/src/astro/ephemeris.hpp) | [`src/astro/ephemeris.cpp`](file:///home/arun/dev/nsa/src/astro/ephemeris.cpp)

### 2.1 Core Data Structures ([`ephemeris.hpp`](file:///home/arun/dev/nsa/src/astro/ephemeris.hpp#L19-L68))
- `UtcDateTime`: Stores calendar `year, month, day, hour, minute, second`.
  - `to_julian_date()` / `from_julian_date()` ([Lines 74–127](file:///home/arun/dev/nsa/src/astro/ephemeris.cpp#L74-L127)): Exact bidirectional conversions between UTC calendar dates and continuous Julian Dates (`double`).
  - `parse_iso()` ([Lines 137–154](file:///home/arun/dev/nsa/src/astro/ephemeris.cpp#L137-L154)): Uses C++23 `std::expected<UtcDateTime, std::string>` to validate user date strings (`YYYY-MM-DD HH:MM`) without throwing exceptions.
- `SelenographicCoord`: Holds `lat_deg` ($-90^\circ$ at South Pole), `lon_deg` ($0^\circ$ facing Earth, $+\text{East}$), and `alt_m` (elevation in meters above the $1737.4\text{ km}$ reference sphere).
- `HorizonCoord`: Holds topocentric `azimuth_deg` ($0^\circ–360^\circ$), `elevation_deg` ($-90^\circ \text{ to } +90^\circ$), and `range_km`.
- `EphemerisState`: Complete snapshot at a Julian Date containing Sub-Solar coordinates, Sub-Earth libration coordinates, topocentric `sun_horizon` and `earth_horizon` at the landing site, and X-band ($8.4\text{ GHz}$) / Ka-band ($26\text{ GHz}$) Free-Space Path Loss in dB.

### 2.2 Key Functions in [`ephemeris.cpp`](file:///home/arun/dev/nsa/src/astro/ephemeris.cpp)
- `Vec3` & `selenographic_to_cartesian()` ([Lines 27–70](file:///home/arun/dev/nsa/src/astro/ephemeris.cpp#L27-L70)): Internal 3D vector helper that converts $(\phi, \lambda, r)$ into Mean-Earth (ME) Cartesian coordinates where $+X$ points to $(0^\circ, 0^\circ)$, $+Y$ to $(0^\circ, +90^\circ\text{E})$, and $+Z$ to $+90^\circ\text{N}$.
- `EphemerisEngine::subpoint_to_horizon()` ([Lines 156–202](file:///home/arun/dev/nsa/src/astro/ephemeris.cpp#L156-L202)):
  1. Computes the 3D position of the landing site $\mathbf{p}_{\text{site}}$ (including terrain + mast altitude) and the 3D position of the target body $\mathbf{p}_{\text{target}}$ (Sun at $\sim 1.496 \times 10^8\text{ km}$ or Earth at $\sim 3.844 \times 10^5\text{ km}$).
  2. Subtracts $\boldsymbol{\rho} = \mathbf{p}_{\text{target}} - \mathbf{p}_{\text{site}}$ to get the exact topocentric line-of-sight vector `los` (which naturally includes planetary parallax and altitude).
  3. Builds the singularity-free **South Pole Grid Tangent Basis** by projecting `ref_earthward = {1, 0, 0}` onto the local tangent plane orthogonal to `up`, so **Azimuth $0^\circ$ always points toward the $0^\circ$ Earthward meridian** at every site near the pole.
- `EphemerisEngine::compute_state()` ([Lines 204–328](file:///home/arun/dev/nsa/src/astro/ephemeris.cpp#L204-L328)):
  - Evaluates the Delaunay arguments ($L', D, M, M', F, \Omega$), sums the periodic series for Moon longitude/latitude/distance, applies Cassini's laws for optical + physical libration (`sub_earth_lat_deg`, `sub_earth_lon_deg`) and solar selenographic coordinates (`sub_solar_lat_deg`, `sub_solar_lon_deg`), and projects both into the landing site's local horizon frame.
- `EphemerisEngine::compute_solar_disk_fraction()` ([Lines 330–347](file:///home/arun/dev/nsa/src/astro/ephemeris.cpp#L330-L347)):
  - Computes the exact fraction $[0.0, 1.0]$ of the circular solar disk ($r_\odot \approx 0.2666^\circ$) visible above the local terrain horizon elevation using the analytical circular-segment area formula.

---

## 3. Terrain & $360^\circ$ Horizon Raycasting Module (`lunar::terrain`)

**Files:** [`src/terrain/south_pole_dem.hpp`](file:///home/arun/dev/nsa/src/terrain/south_pole_dem.hpp) | [`src/terrain/south_pole_dem.cpp`](file:///home/arun/dev/nsa/src/terrain/south_pole_dem.cpp)

### 3.1 Core Data Structures ([`south_pole_dem.hpp`](file:///home/arun/dev/nsa/src/terrain/south_pole_dem.hpp#L16-L48))
- `HorizonSample`: Stores `{azimuth_deg, elevation_deg, obstacle_distance_km}` for a single azimuth direction.
- `HorizonMask`: Holds `std::array<HorizonSample, 720>` ($0.5^\circ$ azimuth resolution across $360^\circ$).
  - `elevation_at_azimuth(az_deg)` ([Lines 31–38](file:///home/arun/dev/nsa/src/terrain/south_pole_dem.cpp#L31-L38)): Performs $O(1)$ wrap-around linear interpolation between adjacent $0.5^\circ$ azimuth bins.
- `LandingSite`: Bundles site metadata (`id, name, region_category, description, science_value, engineering_notes`), `SelenographicCoord coord`, `mast_height_m`, and precomputed `HorizonMask horizon`.

### 3.2 NASA PDS Binary LOLA Reader & Raycaster ([`south_pole_dem.cpp`](file:///home/arun/dev/nsa/src/terrain/south_pole_dem.cpp))
- `latlon_to_xy_km()` & `xy_km_to_latlon()` ([Lines 71–84](file:///home/arun/dev/nsa/src/terrain/south_pole_dem.cpp#L71-L84)):
  - Implements the exact NASA PDS conformal South Polar Stereographic projection $R = 2 R_{\text{Moon}} \tan((90^\circ + \phi)/2)$.
- `try_load_pds_lola_img()` ([Lines 86–119](file:///home/arun/dev/nsa/src/terrain/south_pole_dem.cpp#L86-L119)):
  - Locates `data/LDEM_75S_240M.IMG` ($29\text{ MB}$) and reads all $3812 \times 3812 = 14{,}531{,}344$ signed 16-bit integer laser altimeter samples into `lola_pds_grid_` in a single binary `ifstream::read`.
- `sample_pds_lola_m()` ([Lines 121–150](file:///home/arun/dev/nsa/src/terrain/south_pole_dem.cpp#L121-L150)):
  - Converts $(x_{\text{km}}, y_{\text{km}})$ to floating-point raster indices `samp_f = 1905.5 + y_km / 0.240` and `line_f = 1905.5 - x_km / 0.240`, multiplies the four surrounding `int16_t` samples by `0.5` meters, and returns the bilinearly interpolated elevation.
- `compute_horizon_mask()` ([Lines 396–450](file:///home/arun/dev/nsa/src/terrain/south_pole_dem.cpp#L396-L450)):
  - Fires $720$ radial rays ($0^\circ \text{ to } 359.5^\circ$).
  - Along each ray, steps from $d = 0.24\text{ km}$ out to $d = 220\text{ km}$ ($0.24\text{ km}$ steps in the near field $<15\text{ km}$, $0.48\text{ km}$ in mid field $<60\text{ km}$, $0.96\text{ km}$ in far field).
  - Uses the spherical law of cosines ($\Delta z = R_1\cos\psi - R_0$, $\Delta h = R_1\sin\psi$, $\psi = d/R_{\text{Moon}}$) to compute the exact elevation angle of every terrain point along the curved lunar surface and records the maximum blocking elevation angle and its distance.

---

## 4. Mission Trade-Study & Power/Comm Analyzer (`lunar::mission`)

**Files:** [`src/mission/mission_analyzer.hpp`](file:///home/arun/dev/nsa/src/mission/mission_analyzer.hpp) | [`src/mission/mission_analyzer.cpp`](file:///home/arun/dev/nsa/src/mission/mission_analyzer.cpp)

- `MissionConfig` ([`mission_analyzer.hpp`](file:///home/arun/dev/nsa/src/mission/mission_analyzer.hpp#L18-L37)): Holds simulation window (`start_jd, duration_days, time_step_hours`), hardware parameters (`array_mode, solar_array_area_m2, solar_efficiency, housekeeping_load_kw, battery_capacity_kwh, min_dte_clearance_deg`), and trade-study weights.
- `MissionAnalyzer::analyze_site()` ([`mission_analyzer.cpp`](file:///home/arun/dev/nsa/src/mission/mission_analyzer.cpp#L10-L199)):
  - Steps through the mission timeline (`num_steps` epochs).
  - At each step:
    1. Calls `EphemerisEngine::compute_state(jd, observer_coord)`.
    2. Looks up the local terrain horizon elevation at the Sun's current azimuth and Earth's current azimuth via `site.horizon.elevation_at_azimuth()`.
    3. Computes the visible solar disk fraction, effective solar irradiance ($\text{W/m}^2$) for the chosen solar array geometry, electrical power generated ($\text{kW}$), and updates the battery State-of-Charge ($\text{SoC }\%$).
    4. Tracks continuous darkness streaks (`max_continuous_darkness_hours`), DTE communication blackouts (`max_comm_blackout_hours`), and the longest continuous **Joint Operations ("Golden Window")** span where both solar power and DTE communications are simultaneously active.
  - Computes the weighted `composite_score` ($0–100$).
- `MissionAnalyzer::sweep_annual_windows()` ([Lines 213–243](file:///home/arun/dev/nsa/src/mission/mission_analyzer.cpp#L213-L243)):
  - Sweeps 12 consecutive $29.53\text{-day}$ synodic lunar cycles across a full year so planners can compare seasonal launch windows.
- `export_comparison_csv()`, `export_site_timeline_csv()`, `export_mission_report_markdown()` ([Lines 245–347](file:///home/arun/dev/nsa/src/mission/mission_analyzer.cpp#L245-L347)):
  - Uses C++23 `std::format` to generate clean engineering CSV tables and Markdown trade-study briefs.

---

## 5. OpenGL 3.3 3D Terrain & GPU Shadow Renderer (`lunar::render`)

**Files:** [`src/render/terrain_renderer.hpp`](file:///home/arun/dev/nsa/src/render/terrain_renderer.hpp) | [`src/render/terrain_renderer.cpp`](file:///home/arun/dev/nsa/src/render/terrain_renderer.cpp)

- **Offscreen Framebuffer Object (FBO) ([`ensure_fbo_size()`](file:///home/arun/dev/nsa/src/render/terrain_renderer.cpp#L367-L393)):**
  - Renders the 3D scene into a dynamically resized OpenGL color texture (`color_tex_`, `GL_RGBA8`) + depth/stencil renderbuffer (`GL_DEPTH24_STENCIL8`) so the 3D view embeds seamlessly inside a dockable Dear ImGui window (`ImGui::Image`).
- **Mesh & Heightmap Initialization ([`initialize()`](file:///home/arun/dev/nsa/src/render/terrain_renderer.cpp#L288-L350)):**
  - Samples a $1024 \times 1024$ floating-point texture (`GL_R32F`, `heightmap_tex_`) from `SouthPoleDEM` and uploads a $280 \times 280$ vertex grid (`terrain_vao_`, `terrain_vbo_`, `terrain_ebo_`) with positions $(x, y, z)$ and central-difference surface normals $(n_x, n_y, n_z)$.
- **GLSL Shaders ([Lines 99–245](file:///home/arun/dev/nsa/src/render/terrain_renderer.cpp#L99-L245)):**
  - `kTerrainVS`: Applies vertical exaggeration `u_VertExag` and transforms vertices by `u_ViewProj`.
  - `kTerrainFS`: Executes `compute_raymarched_shadow()` ([Lines 145–176](file:///home/arun/dev/nsa/src/render/terrain_renderer.cpp#L145-L176)) for every pixel, marching 42 steps across `u_HeightMap` toward `u_SunDir` with lunar curvature compensation `d^2 / (2 * 1737.4)`, and shades the surface according to `u_ColorMode` (*Realistic Regolith, LOLA Hypsometric Ramp, Illumination vs. PSR Mask, or Slope Hazard Map*).
- **Screen Projection & Mouse Picking ([Lines 469–547](file:///home/arun/dev/nsa/src/render/terrain_renderer.cpp#L469-L547)):**
  - `project_to_screen()` transforms 3D lunar coordinates `(x_km, y_km, z_km)` through `last_view_proj_` into 2D viewport pixel coordinates for drawing crisp crater/massif labels and landing site pins.
  - `pick_surface_xy_km()` finds the 3D terrain coordinate under a mouse double-click via coarse-to-fine screen-space unprojection.

---

## 6. Interactive Dockable Workstation UI (`lunar::ui`)

**Files:** [`src/ui/app_ui.hpp`](file:///home/arun/dev/nsa/src/ui/app_ui.hpp) | [`src/ui/app_ui.cpp`](file:///home/arun/dev/nsa/src/ui/app_ui.cpp)

- `AppUI::render_frame()` ([Lines 107–164](file:///home/arun/dev/nsa/src/ui/app_ui.cpp#L107-L164)):
  - Advances the real-time playback scrubber if playing, renders the top telemetry header (`draw_top_control_bar()`), constructs the 4-panel dockspace layout via `ImGui::DockBuilder`, and renders the four main panels:
    1. `draw_left_sidebar()` ([Lines 348–504](file:///home/arun/dev/nsa/src/ui/app_ui.cpp#L348-L504)): Candidate Site A vs. Site B selectors, live Mast Height slider (which triggers immediate re-raycasting of the $360^\circ$ horizon), epoch/duration controls, solar array/battery sliders, custom site creator, and CSV/Markdown import/export buttons.
    2. `draw_horizon_skyplot_panel()` ([Lines 506–702](file:///home/arun/dev/nsa/src/ui/app_ui.cpp#L506-L702)): Renders the **$360^\circ$ Cylindrical Horizon Panorama** (`ImPlot::PlotShaded` for terrain silhouette + scatter/line layers for Sun & Earth paths) and the **Polar Grazing Skyplot Dome**.
    3. `draw_3d_terrain_panel()` ([Lines 704–848](file:///home/arun/dev/nsa/src/ui/app_ui.cpp#L704-L848)): Renders the OpenGL FBO viewport, handles left-drag orbit / right-drag pan / scroll zoom / double-click site picking, and overlays `ImDrawList` pins and labels.
    4. `draw_comparison_and_timeline_panel()` ([Lines 850–1068](file:///home/arun/dev/nsa/src/ui/app_ui.cpp#L850-L1068)): Renders the **Multi-Site Comparison Table** (with inline progress bars), the **Synchronized Elevation & Power/Battery Time-Series Plots** (with a draggable vertical time-cursor line `ImPlot::DragLineX`), and the **12-Month Seasonal Window Comparison Table**.
