# ARTEMIS HORIZON — First-Round Prelims Demo Video & Live Pitch Script

This guide provides a **2.5-minute time-stamped live demonstration script** and **recording checklist** for presenting **ARTEMIS HORIZON** (`./build/lunar_planner`) during first-round hackathon prelims.

---

## Pre-Demo Setup Checklist (30 Seconds Before Recording)

1. **Generate All Trade-Study CSVs, Reports, and High-Res Screenshots:**
   ```bash
   ./build/lunar_planner --report --export
   ./build/lunar_planner --capture-screenshots
   ```
   - This populates `./screenshots/` with:
     - `screenshots/00_full_mission_control_dashboard.png` (Full 4-panel Mission Control UI)
     - `screenshots/01_3d_lola_regolith_shadows.png` (3D NASA LOLA Regolith & Raymarched Shadows)
     - `screenshots/02_3d_lola_hypsometric_elevation.png` (3D NASA LOLA Hypsometric Elevation $[-4.2\text{ km}, +7.0\text{ km}]$)
     - `screenshots/03_3d_lola_illumination_vs_psr.png` (Sunlit Peaks of Eternal Light vs. PSR Ice Traps)
     - `screenshots/04_3d_lola_slope_hazard_map.png` (Artemis Lander & Rover Slope Hazard Map: $<7^\circ$ Green, $7^\circ\text{--}15^\circ$ Amber, $>15^\circ$ Red)
     - `screenshots/05_connecting_ridge_360_horizon_chart.png` ($360^\circ$ Local Topographic Horizon Panorama + 29.5-Day Sun & Earth Trajectories)
2. **Launch the Interactive Native C++23 Desktop Application:**
   ```bash
   ./build/lunar_planner
   ```
   - Verify the green badge in the top-left panel reads:
     `[VERIFIED NASA LRO LOLA PDS DEM] NASA LRO LOLA PDS GDR: LDEM_75S_240M.IMG (3812x3812 px, 240 m/pix, 75°S-90°S)`

---

## 2.5-Minute Live Demo & Voiceover Script

### [0:00 – 0:25] The Lunar South Pole Geometry Challenge (Hook)
- **On Screen:** Start with `./build/lunar_planner` open to the 4-panel Mission Control workspace. Slowly orbit the **Bottom-Left 3D LOLA Terrain Viewport** around Shackleton Crater and the Connecting Ridge.
- **Voiceover:**
  > *"At the Lunar South Pole ($84^\circ\text{S}\text{--}90^\circ\text{S}$), the Sun never rises more than $1.5^\circ$ above the horizon, and the Earth bobbles in a $\pm 6.7^\circ$ libration ellipse. That means local mountains—like Malapert Massif at $+5.1\text{ km}$ and Shackleton's $-2.8\text{ km}$ crater floor—completely dictate whether a mission has solar power and Direct-to-Earth communications, or freezes in a 300-hour blackout.*
  > *We built **ARTEMIS HORIZON**, a native C++23 and OpenGL 3.3 mission planner powered directly by NASA's LRO LOLA $240\text{ m/pixel}$ laser altimetry dataset."*

---

### [0:25 – 0:55] $360^\circ$ Spherical Horizon Raycasting & Libration Skyplot
- **On Screen:**
  1. Point to the **Top-Center $360^\circ$ Local Horizon Panorama** showing **Connecting Ridge (Primary Site A, blue)** overlaid with **Malapert Massif (Comparison Site B, orange)**.
  2. Click the **`[Play]`** button in the top bar (or drag the **Time Scrubber Slider**) across the 29.53-day synodic month (`2026-12-15` to `2027-01-13`).
  3. Point to the **Top-Right Polar Skyplot** showing the Earth's cyan libration loop near $0^\circ\text{N}$ azimuth and the Sun's $360^\circ$ gold ring.
- **Voiceover:**
  > *"For any landing site, our engine casts 720 rays at $0.5^\circ$ azimuth resolution out to $220\text{ km}$ across the curved lunar sphere. In the $360^\circ$ Horizon Panorama, Watch the gold solar disk sweep $360^\circ$ around the horizon while the cyan Earth marker traces its monthly libration loop. When we account for the Sun's $0.53^\circ$ angular diameter via circular-segment penumbral integration, Connecting Ridge achieves **100% continuous sunlight** during South Lunar Summer alongside **51.7% Direct-to-Earth communication**."*

---

### [0:55 – 1:30] 4-Layer 3D GPU Terrain Diagnostics & Click-to-Probe Any Coordinate
- **On Screen:**
  1. In the **Bottom-Left 3D LOLA Viewport**, switch the **Color Layer** dropdown through all 4 modes:
     - `1. Realistic Lunar Regolith & Shadows`
     - `2. Hypsometric Elevation (LOLA Color Scale)`
     - `3. Solar Illumination vs. PSR Shadow Mask`
     - `4. Terrain Slope Hazard (<7 deg Safe, >15 deg Danger)`
  2. Hold **`Ctrl + Left-Click`** on a ridge crest in the 3D viewport (or click **`[Raycast & Add Custom Site to Mission List]`** in the left panel).
- **Voiceover:**
  > *"Our OpenGL 3.3 shader raymarches real-time lunar shadows across a $1024 \times 1024$ floating-point LOLA heightmap. Mission planners can toggle between hypsometric elevation, Permanently Shadowed Region ice traps, and an Artemis Lander Slope Hazard Map. Even better, you aren't limited to preset sites: **`Ctrl + Left-Click`** anywhere on the 3D lunar surface unprojects your cursor onto the LOLA DEM and raycasts a brand-new $360^\circ$ horizon profile in under 2 milliseconds."*

---

### [1:30 – 2:05] Interactive EVA / Rover Traverse Path Planner (Ridge-to-PSR Sortie)
- **On Screen:**
  1. In the **Bottom-Right Mission Analytics Panel**, click **Tab 4: `4. EVA / Rover Traverse Planner (Ridge-to-PSR)`**.
  2. Click **`[Preset 1: Safe Ridge-Crest EVA Sortie]`** — point to the green **`FEASIBLE SORTIE`** banner (`4.07 km`, `4.96 hrs`, `Max Slope 7.0° <= 15°`, `Min Battery 83.3%`, `100% Comm`).
  3. Notice the **cyan/green rover polyline (`WP1 -> WP2 -> WP3 -> WP4`)** rendered in 3D on the LOLA terrain.
  4. Now click **`[Preset 2: Shackleton Rim -> PSR Interior Hazard]`** — watch the banner immediately turn red (**`HAZARD ALERT`**) as the plot shows the slope spiking above the $15^\circ$ red threshold and battery draining inside Shackleton's dark floor.
  5. Hold **`Shift + Left-Click`** on the 3D terrain to append a live custom rover waypoint on screen.
- **Voiceover:**
  > *"Once on the surface, astronauts and rovers must travel from sunlit ridge crests toward Permanently Shadowed Regions to prospect for water ice. Our **EVA & Rover Traverse Planner** simulates a time-evolving traverse along multi-waypoint paths—computing solar array recharge, metabolic and drive-motor battery drain, local terrain slope hazards, Direct-to-Earth links, and Line-of-Sight UHF/Wi-Fi relay back to the Base Lander.*
  > *Our Connecting Ridge sortie passes all safety gates with a $7.0^\circ$ max slope and $83.3\%$ minimum battery reserve, whereas descending into Shackleton's interior immediately flags a slope and battery hazard."*

---

### [2:05 – 2:30] 9-Site Trade-Study Matrix, 12-Month Seasonal Sweep & One-Click Export
- **On Screen:**
  1. Click **Tab 1: `1. Multi-Site Trade-Study Comparison Matrix`** and **Tab 3: `3. 12-Month Seasonal Launch Window Sweep`**.
  2. Show how **Connecting Ridge (`100% Sun`, `0h Darkness`)** drops to **`63.7% Sun` (`188h Darkness`)** in April 2027 (South Lunar Winter).
  3. Click **`[Export All CSVs + Report]`** and **`[Save Deck PNGs (./screenshots/)]`** in the top bar.
- **Voiceover:**
  > *"Finally, ARTEMIS HORIZON ranks 9 NASA Artemis III candidate sites side-by-side and sweeps across 12 synodic months to prove why launch epoch selection is life-or-death: the exact same Connecting Ridge site drops from 100% sunlight in December 2026 to a 188-hour blackout in April 2027. With one click, mission planners and educators can export full CSV timelines, Markdown trade-study reports, and high-resolution PNG figures."*

---

## Quick Reference: Key Quantitative Results for Q&A

| Metric / Question from Judges | Verified Value from `ARTEMIS HORIZON` |
| :--- | :--- |
| **Terrain Data Source** | Official NASA LRO LOLA PDS Gridded Data Record `LDEM_75S_240M.IMG` ($3812 \times 3812\text{ px}$, $240\text{ m/px}$, $0.5\text{ m}$ vertical precision) |
| **Top Ranked Summer Sites (Dec 2026)** | **Peak Near Shackleton** (Score `84.8`, `100%` Sun, `56.5%` DTE), **de Gerlache Rim 1** (Score `84.7`, `100%` Sun, `56.2%` DTE), **Connecting Ridge** (Score `83.1`, `100%` Sun, `51.7%` DTE) |
| **Highest Earth Comm Relay Site** | **Mons Mouton** (`86.2%` DTE Comm, `+6053 m` elevation) & **Malapert Massif** (`75.6%` DTE Comm, `+5168 m` elevation) |
| **Seasonal Variation (Connecting Ridge)** | **Dec 2026 / Jan 2027:** `100.0%` Sunlight (`0.0 hrs` darkness) vs. **Apr 2027:** `63.7%` Sunlight (`188.0 hrs` continuous darkness) |
| **Safe EVA Sortie (Connecting Ridge)** | `4.07 km` round-trip, `4.96 hrs` duration, `7.0°` max slope ($\le 15^\circ$ limit), `83.3%` min battery SoC, `100.0%` comm (`81%` DTE / `50%` Base Relay) |
