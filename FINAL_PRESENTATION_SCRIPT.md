# ARTEMIS HORIZON — Final Presentation & Live Demonstration Script

**Project Title:** **ARTEMIS HORIZON** — Native C++23 Lunar South Pole ($84^\circ\text{S}\text{--}90^\circ\text{S}$) Illumination, Direct-to-Earth Communication, Powered Crater Descent & EVA Traverse Mission Planner  
**Dataset:** Official NASA LRO LOLA PDS Gridded Data Record (`data/LDEM_75S_240M.IMG`, $3812 \times 3812\text{ px}$, $240\text{ m/px}$, $0.5\text{ m}$ vertical precision)  
**Tech Stack:** Modern C++23 (`clang++-20`), OpenGL 3.3 Core GLSL Shaders, GLFW3, Dear ImGui (Docking), ImPlot, CMake + Ninja  

---

## How to Use This Script
- **Full Final-Round Pitch + Live Demo Track:** **6 Minutes** (5 minutes structured presentation + live demo, followed by Q&A).
- **Condensed Speed Track:** Follow the **[BOLD VOICEOVER]** paragraphs only for a tight **3-Minute** pitch.
- **Stage Direction Tags:**
  - 🎤 **[VOICEOVER]** — Exact spoken script for the presenter.
  - 🖥️ **[ON SCREEN / LIVE ACTION]** — Exact tab, button, or 3D camera action to perform in `./build/lunar_planner` (or corresponding slide figure from `./screenshots/`).

---

## Pre-Presentation Launch Sequence (60 Seconds Before Going Live)

```bash
# 1. Verify all 7 CSV/Markdown mission reports are freshly exported:
./build/lunar_planner --report --export

# 2. Launch the interactive OpenGL 3.3 Mission Control GUI:
./build/lunar_planner
```
- **Initial GUI State Check:**
  - Top-left green badge displays: `[VERIFIED NASA LRO LOLA PDS DEM] LDEM_75S_240M.IMG (3812x3812 px, 240 m/pix, 75°S-90°S)`.
  - Primary Site A = `Connecting Ridge (Shackleton-de Gerlache)`.
  - Comparison Site B = `Malapert Massif Summit`.
  - 3D Viewport Layer = `2. Hypsometric Elevation (LOLA Color Scale)`.

---

## ACT I: The Hook — Why the Lunar South Pole is an Astrodynamics Puzzle (0:00 – 0:50)

🖥️ **[ON SCREEN / LIVE ACTION]:**
- Start with the full 4-panel **ARTEMIS HORIZON** dashboard visible (`screenshots/00_full_mission_control_dashboard.png`).
- Slowly left-drag in the **Bottom-Left 3D LOLA Terrain Viewport** to orbit around the central **Shackleton Crater** bowl ($21\text{ km}$ diameter, $4.2\text{ km}$ deep) and the **Connecting Ridge**.

🎤 **[VOICEOVER]:**
> **"Good morning/afternoon, judges. Humanity is returning to the Moon—not to the flat equatorial plains of Apollo, where the Sun rises overhead for 14 straight days and Earth sits fixed at the zenith—but to the Lunar South Pole, between $84^\circ$ and $90^\circ$ South.**
>
> **At the South Pole, the rules of spaceflight change completely. Because the Moon's spin axis is tilted by just $1.54^\circ$ to the ecliptic, the Sun never rises high in the sky—it skims horizontally around the $360^\circ$ horizon at grazing angles of $-1.5^\circ$ to $+1.5^\circ$. Meanwhile, Earth doesn't stay still: optical libration in latitude and longitude causes Earth to bobble in a $\pm 6.7^\circ$ ellipse right along the northern horizon.**
>
> **Combine that grazing geometry with the most extreme terrain on the Moon—craters like Shackleton and Shoemaker plunging $4\text{ kilometers}$ below datum right next to mountains like Mons Mouton and Nobile risingNearly $7\text{ kilometers}$ above—and moving a lander just $2\text{ kilometers}$ across a ridge is the difference between $100\%$ continuous solar power and a catastrophic 300-hour blackout.**
>
> **To solve this for both mission engineers and educators, we built ARTEMIS HORIZON—a zero-latency native C++23 and OpenGL 3.3 mission simulator powered directly by NASA's Lunar Reconnaissance Orbiter laser altimetry."**

---

## ACT II: Scientific Authenticity & Mathematical Engine (0:50 – 1:45)

🖥️ **[ON SCREEN / LIVE ACTION]:**
- Point to the **Top-Left Green NASA LOLA Verification Badge**.
- Point to the **Top-Center $360^\circ$ Local Topographic Horizon Panorama** and **Top-Right Polar Skyplot**.
- Click **`[Play]`** (or scrub the **Mission Timeline Slider**) so the gold Sun marker sweeps $360^\circ$ across the terrain horizon while the cyan Earth marker traces its libration ellipse.

🎤 **[VOICEOVER]:**
> **"We didn't use synthetic noise or mock data. Under the hood, ARTEMIS HORIZON ingests NASA's official Planetary Data System binary gridded dataset `LDEM_75S_240M.IMG`—over $14.5\text{ million}$ laser altimetry measurements at $240\text{ meters per pixel}$ and half-meter vertical precision.**
>
> **Our C++23 engine solves four coupled physics problems in real time:**
> 1. **First, Analytical Lunar Ephemeris & Cassini's Laws:** Using Jean Meeus's Ch. 47 & 53 and ELP-2000/82 series, we compute sub-solar and sub-Earth selenographic coordinates—including optical and physical libration—at any UTC date.
> 2. **Second, Singularity-Free Polar Topocentric Frame:** Because standard East-North-Up coordinates collapse at $90^\circ\text{ South}$, we construct an exact orthonormal tangent basis transformation onto a unified South Pole Grid where $0^\circ$ Azimuth always points along the Prime Meridian toward Earth.
> 3. **Third, $360^\circ$ Spherical Horizon Raycasting:** For any site, we march 720 rays at $0.5^\circ$ azimuth increments out to $220\text{ km}$, applying the exact spherical lunar curvature drop $\Delta z = -d^2 / (2 R_{\text{Moon}})$ at every step.
> 4. **Fourth, Penumbral Circular-Segment Solar Disk Overlap:** At grazing polar angles, the Sun is not a point source—its $0.53^\circ$ disk can straddle a mountain ridge for hours. We integrate the exact circular-segment area of the solar disk protruding above the local terrain mask to compute true Watt-per-square-meter solar flux and lithium-ion battery State of Charge."**

---

## ACT III: Multi-Site Trade Study & 12-Month Launch Window Sweep (1:45 – 2:45)

🖥️ **[ON SCREEN / LIVE ACTION]:**
- In the **Bottom-Right Panel**, show **Tab 1 (`1. Multi-Site Trade-Study Comparison Matrix`)**.
- Click between **Connecting Ridge**, **Malapert Massif Summit**, **Mons Mouton**, and **Shackleton Interior Floor**.
- Switch to **Tab 2 (`2. Elevation, Solar Power & Battery Timeline`)** and **Tab 3 (`3. 12-Month Seasonal Launch Window Sweep`)**.

🎤 **[VOICEOVER]:**
> **"Look at our 9-Site Trade-Study Matrix in Tab 1 during South Lunar Summer (December 2026):**
> - **Peak Near Shackleton ($84.8$ score), de Gerlache Rim 1 ($84.7$), and Connecting Ridge ($83.1$) achieve $100.0\%$ continuous sunlight—zero hours of darkness across the entire 29.5-day synodic month—while maintaining $51.7\%$ to $56.5\%$ Direct-to-Earth communication.**
> - **Compare that with Mons Mouton ($+6053\text{ m}$) and Malapert Massif ($+5168\text{ m}$): because of their extreme elevation facing Earth, they dominate Direct-to-Earth communications at $86.2\%$ and $75.6\%$ uptime, making them ideal communication relay towers, even though they experience $60$ to $322\text{ hours}$ of shadow.**
>
> **Now look at Tab 3—our 12-Month Seasonal Launch Window Sweep. Why does launch date matter? Because of the $1.54^\circ$ obliquity cycle, the exact same Connecting Ridge pad that enjoys $100\%$ illumination and $0\text{ hours}$ of darkness in December 2026 and January 2027 drops to $63.7\%$ illumination with a $188\text{-hour}$ continuous blackout in April 2027. Our tool pinpoints the exact 'Golden Mission Windows' where sunlight and Earth visibility overlap."**

---

## ACT IV: Simulating Powered Descent & Touchdown Across 10 South Pole Craters (2:45 – 4:00)

🖥️ **[ON SCREEN / LIVE ACTION]:**
- In the **Bottom-Left 3D LOLA Viewport**, switch the **Color Layer** dropdown to **`4. Terrain Slope Hazard (<7 deg Safe, >15 deg Danger)`** (`screenshots/04_3d_lola_slope_hazard_map.png`).
- In the **Bottom-Right Panel**, click **Tab 5 (`5. Crater Powered Descent & Landing Sim`)**.
- Select **`Shackleton Crater — Deep PSR Floor [-2836 m]`** from the **Target Crater** dropdown.
- First, drag the **Glide Angle (`°`)** slider down to **`12.0°`** — show the trajectory line turning **RED** (`CRATER WALL COLLISION`) as it clips Shackleton's $+1721\text{ m}$ rim wall in the left cross-section plot and on the 3D arc!
- Next, click **`[Auto-Optimize Safe Corridor]`** — watch the simulator automatically rotate the approach azimuth to **`210°`** and steepen the glide slope to **`20.3°`** (above the $18.8^\circ$ minimum required angle), turning the trajectory **GREEN** (`SAFE TOUCHDOWN FEASIBLE`, Rim Clearance `$+323\text{ m}$`).
- Switch the dropdown to **`de Gerlache Crater — Eastern Rim Massif [+1805 m]`** and **`Shoemaker Crater — Floor Volatile Basin [-3932 m]`** to compare rim vs. floor landings.

🎤 **[VOICEOVER]:**
> **"A major question for Artemis and robotic volatile-prospecting missions is: Can we land directly on different crater rims—or even descend $4\text{ kilometers}$ down into a Permanently Shadowed Crater Floor?**
>
> **In Tab 5, we built a 3-Phase Powered Descent & Crater Touchdown Simulator across 10 South Pole crater targets—spanning Shackleton, Shoemaker, Haworth, de Gerlache, Faustini, Cabeus, and Nobile.**
>
> **Watch what happens when we target the bottom of Shackleton Crater at $-2,836\text{ meters}$ using a standard Apollo-style $12^\circ$ approach glide slope: our cross-section plot and 3D trajectory arc immediately turn red, flagging a Crater Wall Collision! Why? Because Shackleton's rim rises $+4.5\text{ kilometers}$ above its floor just $10\text{ kilometers}$ uprange.**
>
> **When we click `[Auto-Optimize Safe Corridor]`, our engine scans all $360^\circ$ around the crater at $5^\circ$ resolution—shown in the right-hand clearance chart—identifying an optimal saddle corridor at Azimuth $210^\circ$ and computing that a minimum flight-path angle of $18.8^\circ$ is required to clear the rim by at least $150\text{ meters}$. It also integrates the Tsiolkovsky rocket equation across orbital braking, rim-gate pitchover, and a 25-second hazard-avoidance hover ($\Delta v = 2,578\text{ m/s}$), scans a $250\text{-meter}$ $3\sigma$ landing dispersion footprint on the LOLA DEM, and automatically switches the GNC sensor suite to Active 3D Flash Lidar for dark PSR touchdown."**

---

## ACT V: Surface EVA & Rover Traverse Path Planner (4:00 – 4:55)

🖥️ **[ON SCREEN / LIVE ACTION]:**
- Click **Tab 4 (`4. EVA / Rover Traverse Planner (Ridge-to-PSR)`)**.
- Click **`[Preset 1: Safe Ridge-Crest EVA Sortie]`** — point to the green `FEASIBLE SORTIE` banner (`4.07 km`, `4.96 hrs`, `Max Slope 7.0° <= 15°`, `Min Battery 83.3%`, `100% Comm`).
- Click **`[Preset 2: Shackleton Rim -> PSR Interior Hazard]`** — point to the red `HAZARD ALERT` banner as slope spikes above $15^\circ$ and battery drains in shadow.
- In the **3D LOLA Viewport**, hold **`Shift + Left-Click`** to drop a live custom rover waypoint on the terrain, and **`Ctrl + Left-Click`** to raycast a custom landing site in $<2\text{ ms}$.

🎤 **[VOICEOVER]:**
> **"Once on the surface, how do astronauts or a VIPER-class rover safely sample water ice? In Tab 4, our EVA & Rover Traverse Planner simulates surface sorties along multi-waypoint paths.**
>
> **At every $100\text{-meter}$ step, we compute solar array charging, drivetrain climbing power, local LOLA slope angle, Direct-to-Earth link availability, and surface-to-surface UHF/Wi-Fi Line-of-Sight relay back to the Base Lander mast.**
>
> **Preset 1 along the Connecting Ridge crest completes a $4.07\text{ km}$ science sortie with a safe $7.0^\circ$ maximum slope, $83.3\%$ minimum battery reserve, and $100\%$ continuous communications. By contrast, Preset 2 down Shackleton's inner wall immediately triggers a slope and battery hazard alert. And with `Shift + Left-Click` or `Ctrl + Left-Click` directly on the 3D terrain, planners can interactively design custom landing sites and rover routes anywhere on the South Pole in milliseconds."**

---

## ACT VI: Dual-Audience Design, Exports & Closing Summary (4:55 – 5:30)

🖥️ **[ON SCREEN / LIVE ACTION]:**
- Toggle the top-bar mode switch from **`[Mission Planner (Technical)]`** to **`[Educator / Guided Story]`** to show the interactive plain-English astronomy explainers.
- Click **`[Export All CSVs + Report]`** and **`[Save Deck PNGs (./screenshots/)]`**.

🎤 **[VOICEOVER]:**
> **"Finally, ARTEMIS HORIZON bridges rigorous aerospace engineering and public STEM education. Switching to Educator Mode transforms the interface into a guided interactive lesson on lunar obliquity, Earth libration, and cryogenic water-ice traps—while one-click exports generate complete CSV timelines, Markdown trade-study reports, and high-resolution PNG figures.**
>
> **By uniting verified NASA LRO LOLA laser altimetry, analytical astrodynamics, 10-crater powered descent simulation, and surface rover traverse planning in a single native C++23 application, ARTEMIS HORIZON turns the complex geometry of the Lunar South Pole into actionable mission intelligence. Thank you—we are ready for your questions."**

---

## Judge Q&A Defense Cheat Sheet (Keep Open During Questions)

| Potential Judge Question | Concise, Technical Answer |
| :--- | :--- |
| **1. "How accurate is your terrain data, and how do you map latitude/longitude to pixels?"** | We use NASA's official LRO LOLA Planetary Data System binary GDR `LDEM_75S_240M.IMG` ($3812 \times 3812$ signed 16-bit integers, `SCALING_FACTOR = 0.5 m`, `MAP_SCALE = 240 m/px`). We implement the exact NASA PDS South Polar Stereographic projection $R = 2 R_{\text{Moon}} \tan((90^\circ + \phi)/2)$ with sub-pixel bilinear interpolation across all $14.53\text{ million}$ samples. |
| **2. "How do you handle the coordinate singularity at $90^\circ\text{ South}$?"** | Standard spherical East/North unit vectors become singular at $\phi = -90^\circ$. We project all vectors into a singularity-free **South Pole Orthonormal Tangent Basis** $(\hat{\mathbf{e}}_E, \hat{\mathbf{e}}_N, \hat{\mathbf{e}}_U)$ and transform local azimuths by $\text{Az}_{\text{grid}} = \text{ wrap}_{360}(\text{Az}_{\text{local}} + \lambda)$, so $0^\circ$ Azimuth always aligns with the $0^\circ$ Prime Meridian (mean Earth direction) everywhere on the polar cap. |
| **3. "Do you account for lunar curvature when raycasting shadows and horizons?"** | Yes. Because the Moon's radius is only $1737.4\text{ km}$ ($27\%$ of Earth's), the horizon drops rapidly with distance: $\Delta z \approx -d^2 / (2 R_{\text{Moon}})$. At $d = 100\text{ km}$, curvature drops a $2.88\text{ km}$ mountain completely below the local horizontal plane. Every horizon ray and 3D shadow raymarch includes this exact spherical drop term. |
| **4. "Why does landing inside Shackleton or Faustini crater floor require a much steeper approach than landing on a rim?"** | Shackleton's floor sits at $-2836\text{ m}$ while its rim wall rises to $+1721\text{ m}$—a $4.55\text{ km}$ vertical wall just $10.5\text{ km}$ from the center. A standard $10^\circ\text{--}14^\circ$ approach clips the rim. Our $360^\circ$ corridor scanner proves you must enter via the Azimuth $210^\circ$ saddle at a flight-path angle $\gamma \ge 18.8^\circ$ and rely on active 3D Flash Lidar since the floor is in permanent shadow ($0\%$ sunlight, $0\%$ Direct-to-Earth comm). |
| **5. "How do you model partial eclipses of the Sun by local mountain ridges?"** | The Sun subtends an angular diameter of $\sim 0.533^\circ$. Rather than a binary step function, we compute the exact geometric area of a circular segment of radius $R_\odot$ cut by a straight horizon chord at offset $d = \text{El}_\odot - \text{El}_{\text{mask}}$, giving smooth penumbral solar flux and realistic battery discharge transitions. |
