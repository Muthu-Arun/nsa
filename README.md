# ARTEMIS HORIZON // Lunar South Pole Illumination & DTE Comm Planner (C++23)

An interactive native **C++23** mission planning and terrain horizon visualization tool for **Lunar South Pole ($84^\circ\text{S}–90^\circ\text{S}$) missions**. Built to help mission planners, educators, and the public rapidly compare candidate Artemis landing sites and mission dates by visualizing **Sun** and **Earth** trajectories against raycasted $360^\circ$ local terrain horizons.

---

## Key Capabilities

1. **C++23 Selenographic Ephemeris & Libration Solver (`src/astro/ephemeris.hpp/.cpp`)**
   - Computes Sub-Solar and Sub-Earth selenographic coordinates using analytical lunar theory (Meeus Ch. 47 & 53, IAU $1.5424^\circ$ lunar axial tilt, $5.145^\circ$ orbital inclination, $18.6\text{-year}$ nodal regression, and optical + physical libration in latitude and longitude).
   - Transforms positions into a singularity-free **South Pole Grid Topocentric Horizon Frame** (`Azimuth 0° = Nearside / Earthward 0° Meridian`, `90° = East`, `180° = Farside`, `270° = West`).
   - Models the **finite angular diameter of the Solar disk ($\sim 0.533^\circ$)** and **Earth disk ($\sim 1.90^\circ$)** to accurately capture grazing penumbral illumination along polar crater rims and X-band / Ka-band Free-Space Path Loss (FSPL).

2. **LOLA-Calibrated South Pole DEM & $360^\circ$ Spherical Horizon Raycaster (`src/terrain/south_pole_dem.hpp/.cpp`)**
   - Models a $320\text{ km} \times 320\text{ km}$ polar stereographic Digital Elevation Model around the Lunar South Pole, including **Shackleton, de Gerlache, Shoemaker, Faustini, Haworth, Sverdrup, Slater, Nobile, Cabaeus, Amundsen, Malapert Massif, Mons Mouton (Leibnitz $\beta$), Connecting Ridge, and Peak Near Shackleton**.
   - Raymarches in $0.5^\circ$ azimuth increments ($720$ bins) out to $165\text{ km}$ accounting for lunar planetary curvature drop ($\Delta h \approx d^2 / 2 R_{\text{Moon}}$) and lander solar/antenna mast height.
   - Supports **double-clicking anywhere on the 3D terrain** to dynamically spawn a custom site and raycast its $360^\circ$ horizon in real time, plus CSV Horizon Import/Export.

3. **Real-Time OpenGL 3.3 3D Terrain & GPU-Raymarched Shadows (`src/render/terrain_renderer.hpp/.cpp`)**
   - Interactive 3D viewport with orbit/pan/zoom camera, vertical exaggeration (`1x–6x`), and 3D line-of-sight rays toward the Sun (Gold) and Earth (Cyan).
   - Per-pixel **GLSL heightmap-raymarched lunar shadows** across craters and massifs.
   - Four surface shader layers:
     - *Realistic Lunar Regolith*
     - *LOLA Hypsometric Elevation Ramp*
     - *High-Contrast Illumination vs. PSR Shadow Mask*
     - *Landing Slope Hazard Map*

4. **Multi-Site & Multi-Date Trade-Study Matrix (`src/mission/mission_analyzer.hpp/.cpp` & `src/ui/app_ui.hpp/.cpp`)**
   - Side-by-side comparison of **9 curated Artemis III & PSR reference sites** (plus custom sites) across:
     - **Solar Illumination %**, Mean & Peak Electrical Power ($\text{kW}$), Longest Continuous Darkness ($\text{hours}$), and Battery State-of-Charge ($\text{SoC }\%$).
     - **Direct-to-Earth (DTE) Communication Window %** and Longest Comm Blackout ($\text{hours}$).
     - **Joint Operations ("Golden Window") %** when both Solar Power and DTE Comm are simultaneously active.
   - **12-Month Synodic Date Window Sweep** to rapidly compare seasonal mission dates across a full year.
   - **Educator & Public Guided Mode** with interactive lessons explaining Peaks of Eternal Light, Permanently Shadowed Regions (PSRs), Earth's libration wobble, and vertical vs. horizontal solar arrays.

---

## Building & Running (`clang++-20` / C++23)

### Build with CMake & Ninja
```bash
cmake -B build -G Ninja
cmake --build build
```

### Launch Interactive OpenGL Desktop GUI
```bash
./build/lunar_planner
```

### Run Headless CLI Trade-Study & Export CSV/Markdown Reports
```bash
./build/lunar_planner --report --export
```
Optional flags:
- `--start "YYYY-MM-DD HH:MM"` — Set custom UTC start epoch (e.g. `--start "2026-12-15 00:00"`).
- `--days 29.53` — Set mission analysis window duration in Earth days.
- `--export` — Generate `mission_comparison.csv`, `active_site_timeline.csv`, `mission_trade_study_report.md`, and `connecting_ridge_horizon.csv`.
