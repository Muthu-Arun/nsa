# Prompt to Generate First-Round Prelims Pitch Deck (PPT)

Copy and paste the prompt below into your presentation generator (Gamma, ChatGPT/Claude, Copilot, Canva, or Marp):

---

Create a 10-slide technical pitch deck for a NASA Space Apps / Aerospace Hackathon First-Round Prelims presentation.

### Project Title
**ARTEMIS HORIZON: High-Speed C++23 Lunar South Pole Illumination & Direct-to-Earth (DTE) Communication Mission Planner**

### Visual Theme & Aesthetic
- **Theme:** Deep-Space Aerospace Telemetry Dark Mode (NASA / JPL / SpaceX Mission Control style).
- **Color Palette:** Deep Lunar Navy (`#0B1221`) background, Solar Gold (`#FFD13B`) for solar illumination/power, Earth Link Cyan (`#2EDBFA`) for Direct-to-Earth communications, Emerald (`#38E085`) for "Golden Windows" (joint operations), and Crimson (`#F5525C`) for shadow/blackout hazards.
- **Typography:** Clean geometric sans-serif headers (e.g., Inter / Space Grotesk / Rajdhani) + monospace telemetry numbers.

---

### Slide-by-Slide Structure & Content

#### Slide 1: Title & Hook
- **Headline:** ARTEMIS HORIZON // Lunar South Pole Mission & Horizon Planner
- **Sub-headline:** Transforming 14.5 Million NASA LRO LOLA Laser Altimeter Points into Real-Time Solar Power & Direct-to-Earth Communication Decisions.
- **Tagline:** Built for Mission Planners, Educators, and the Public — Powered by Native C++23 & OpenGL 3.3.
- **Visual Cue:** Split hero visual showing the 3D Lunar South Pole with grazing golden sunlight shadows alongside a 360° terrain horizon panorama chart.

#### Slide 2: The Problem — Why the Lunar South Pole (84°S–90°S) is Unforgiving
- **Extreme Grazing Sunlight:** Because the Moon’s axial tilt is only 1.54°, the Sun never rises high at the South Pole—it skims the horizon at -2° to +3°. A 2 km mountain casts shadows 60+ km long.
  - **Peaks of Eternal Light (PELs):** High ridges receive >85%–100% sunlight in summer (vital for solar power).
  - **Permanently Shadowed Regions (PSRs):** Adjacent crater floors (like Shackleton at -2,836 m) are in 100% darkness—trapping water ice for science, but lethal to solar landers without careful battery sizing.
- **Libration-Driven Earth Blackouts:** Earth also sits near the horizon and wobbles in a ±6.7° latitude by ±7.9° longitude optical libration loop every ~27.3 days. If a local crater rim blocks Azimuth 0° (Nearside), Direct-to-Earth (DTE) radio communication is severed.
- **The Bottleneck:** Existing tools (JPL SPICE scripts, GIS DEM pipelines, STK) have steep learning curves and cannot compare multiple landing sites and dates interactively in real time.

#### Slide 3: Our Solution — ARTEMIS HORIZON
- **One Unified Native Workstation:** Replaces slow offline scripts with a 60+ FPS native C++23 desktop & CLI mission trade-study suite.
- **Three Core Capabilities:**
  1. **Instant 360° Horizon Raycasting:** Click anywhere on the Lunar South Pole or choose from 9 curated Artemis III sites to raycast a 720-bin (0.5° resolution) 360° terrain horizon mask in <2 milliseconds.
  2. **Coupled Sun + Earth + Hardware Simulation:** Overlays Sun and Earth trajectories onto the local terrain mask, modeling finite solar disk grazing (penumbrae), vertical solar mast power (kW), battery State-of-Charge (SoC %), and X/Ka-band DTE comm windows.
  3. **Audience-Adaptive Modes:** Switches seamlessly between **Engineering Mission Planner Mode** (power/link budgets, CSV/Markdown export) and **Educator & Public Guided Mode** (interactive physics lessons).

#### Slide 4: Authentic NASA Data & Physics Pipeline
- **Real NASA Spacecraft Topography:**
  - Directly ingests NASA Lunar Reconnaissance Orbiter (LRO) Lunar Orbiter Laser Altimeter (LOLA) Planetary Data System (PDS) binary DEM: `LDEM_75S_240M.IMG` (3,812 × 3,812 int16 grid = 14.53 million laser altimetry measurements at 240 m/pixel, 0.5 m vertical precision from 75°S to 90°S).
- **Analytical Selenographic Ephemeris (~0.02°–0.05° precision):**
  - Meeus Ch. 47 & 53 + ELP-2000/82 periodic perturbations + Cassini’s laws + optical & physical libration in the `MEAN EARTH / POLAR AXIS` frame.
- **Singularity-Free South Pole Grid Tangent Frame:**
  - Eliminates the -90° pole azimuth singularity so Azimuth 0° always aligns with the Earthward 0° meridian across all polar sites, enabling direct Site-A vs. Site-B horizon overlays.

#### Slide 5: Deep-Dive — Curved-Moon Raycasting & GPU Shadow Shaders
- **Spherical Horizon Raycaster (720 Bins out to 220 km):**
  - Accounts for lunar planetary curvature drop ($\Delta z \approx d^2 / 2R_{\text{Moon}}$ where $R_{\text{Moon}} = 1737.4\text{ km}$) and adjustable lander mast height ($0.5\text{ m} - 30\text{ m}$).
- **Finite Solar Disk Penumbral Grazing Model:**
  - Models the Sun’s 0.533° angular diameter using exact circular-segment area overlap when skimming mountain ridges.
- **Real-Time OpenGL 3.3 GLSL Fragment Raymarching:**
  - Uploads a 1024×1024 `GL_R32F` floating-point LOLA heightmap to the GPU and raymarches 42 steps per pixel toward the instantaneous 3D Sun vector for zero-aliasing polar shadows at 60 FPS.

#### Slide 6: Core Visualizations (The 4-Panel Mission Control Interface)
- **Panel 1 — 360° Cylindrical Horizon Panorama:** Rugged terrain silhouette for Site A + comparison overlay for Site B, showing the Sun's 29.5-day path (gold = lit, red = occluded) and Earth's 27.3-day libration loop (cyan).
- **Panel 2 — Polar Grazing Skyplot Dome:** Top-down radar view zoomed into the critical -10° to +15° horizon band.
- **Panel 3 — Interactive 3D Lunar South Pole Terrain Viewer:** 4 shader layers (*Realistic Regolith, LOLA Hypsometric Elevation, Illumination vs. PSR Mask, Landing Slope Hazard Map*) + double-click surface picking.
- **Panel 4 — Synchronized Timelines & 12-Month Seasonal Sweep:** Draggable time scrubber syncing elevation margins, kW power generation, and battery depletion curves.

#### Slide 7: Real Results — Artemis III Multi-Site Trade Study (Dec 2026 Summer Lunation)
Include this data table generated by our C++23 engine on NASA LRO LOLA data:

| Candidate Landing Site | LOLA Coords | Elev (m) | Sunlight % | DTE Comm % | Joint Ops % | Max Darkness | Score |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **Peak Near Shackleton** | 88.81°S, 123.7°E | +1,644 m | **100.0%** | 56.5% | 56.5% | 0.0 hrs | **84.8** |
| **de Gerlache Rim 1** | 88.67°S, -68.2°E | +1,808 m | **100.0%** | 56.2% | 56.2% | 0.0 hrs | **84.7** |
| **Connecting Ridge** | 89.44°S, -137.5°E | +1,953 m | **100.0%** | 51.7% | 51.7% | 0.0 hrs | **83.1** |
| **Shackleton Crater Rim** | 89.78°S, -156.3°E | +1,726 m | **100.0%** | 49.2% | 49.2% | 0.0 hrs | **82.2** |
| **Malapert Massif Summit** | 85.99°S, 2.1°E | +5,168 m | 91.6% | **75.6%** | **67.1%** | 60.0 hrs | **78.2** |
| **Mons Mouton (Leibnitz β)** | 84.83°S, 34.2°E | +6,053 m | 54.8% | **86.2%** | 41.0% | 322.0 hrs | **53.8** |
| **Shackleton Floor (PSR)** | 89.63°S, 118.9°E | -2,836 m | **0.0%** | **0.0%** | **0.0%** | 712.0 hrs | **0.1** |

- **Key Insight Shown by Tool:** Polar crests (*Connecting Ridge, de Gerlache Rim*) maximize solar power (100% in summer), while nearside peaks (*Malapert Massif, Mons Mouton*) maximize Direct-to-Earth communication (75%–86%).

#### Slide 8: Why Native C++23 Beats Browser/Script Tools
- **Compiler & Stack:** Clang 20 (`-std=c++23`), CMake + Ninja, OpenGL 3.3 Core, GLFW3, Dear ImGui (Docking), ImPlot.
- **Performance:**
  - Loads 28 MB binary LOLA DEM (`14.5M` points) in **<15 ms**.
  - Raycasts 720 azimuths × 300 radial steps across curved lunar terrain in **<2 ms** on CPU.
  - Sweeps a full year (12 synodic lunar cycles) of power & comm windows in **<20 ms**.
- **Dual Mode:** Runs as an interactive 60 FPS desktop GUI (`./lunar_planner`) OR headless CLI batch reporter (`./lunar_planner --report --export`) for automated engineering pipelines.

#### Slide 9: Impact for Planners, Educators, and the Public
- **For Mission Planners & Engineers:** Rapidly identifies "Golden Mission Windows" (simultaneous Sun + Earth visibility), sizes lander battery capacity (kWh) against worst-case eclipse duration, and quantifies mast-height trade-offs.
- **For Educators & Students:** Interactive Guided Scenarios demonstrate why horizontal solar panels fail at the South Pole ($\sin 2^\circ \approx 3.5\%$ efficiency vs. 100% on a vertical tracking mast) and why PSR cold traps preserve ancient water ice right next to sunlit rims.
- **For the Public:** Demystifies Artemis III landing site selection through an intuitive 3D interactive lunar globe/terrain explorer.

#### Slide 10: Roadmap & Live Demo Callout
- **Completed for Prelims:**
  - Full C++23 Ephemeris + Libration solver
  - Real NASA LRO LOLA (`LDEM_75S_240M.IMG`) 3D terrain & 360° horizon raycaster
  - Interactive 4-panel OpenGL/ImPlot GUI + CSV/Markdown report generator
- **Next Steps (Finals Roadmap):**
  - Multi-resolution LOLA tile streaming down to 5 m/pixel (`LDEM_875S_5M.IMG`) for boulder-scale rover path planning
  - Lunar relay satellite constellation visibility (Lunar Gateway NRHO orbit pass calculator) alongside Direct-to-Earth links
  - Surface thermal & Earthshine illumination modeling inside PSR craters
