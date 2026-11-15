# Mathematical Foundations & Algorithms of ARTEMIS HORIZON

This document provides a complete mathematical and algorithmic reference for **ARTEMIS HORIZON**, detailing every equation, coordinate frame transformation, numerical constant, and algorithm implemented in the C++23 codebase (`src/astro/`, `src/terrain/`, `src/mission/`, and `src/render/`).

---

## Table of Contents
1. [Physical & Astrodynamic Constants](#1-physical--astrodynamic-constants)
2. [Time Systems & Julian Date Algorithms](#2-time-systems--julian-date-algorithms)
3. [Analytical Lunar Orbital Mechanics (Meeus / ELP-2000)](#3-analytical-lunar-orbital-mechanics-meeus--elp-2000)
4. [Cassini's Laws & Selenographic Libration (Sub-Earth & Sub-Solar Points)](#4-cassinis-laws--selenographic-libration-sub-earth--sub-solar-points)
5. [Singularity-Free South Pole Topocentric Horizon Frame](#5-singularity-free-south-pole-topocentric-horizon-frame)
6. [NASA PDS Polar Stereographic Projection & Bilinear LOLA DEM Sampling](#6-nasa-pds-polar-stereographic-projection--bilinear-lola-dem-sampling)
7. [Curved-Moon Spherical 360° Horizon Raycasting Algorithm](#7-curved-moon-spherical-360-horizon-raycasting-algorithm)
8. [Finite Solar & Earth Disk Penumbral Grazing Geometry](#8-finite-solar--earth-disk-penumbral-grazing-geometry)
9. [Solar Array Power, Battery ODE Integration & RF Link Budget](#9-solar-array-power-battery-ode-integration--rf-link-budget)
10. [Real-Time GPU Heightmap Shadow Raymarching & 3D Surface Unprojection](#10-real-time-gpu-heightmap-shadow-raymarching--3d-surface-unprojection)

---

## 1. Physical & Astrodynamic Constants

Implemented in [`src/astro/ephemeris.hpp`](file:///home/arun/dev/nsa/src/astro/ephemeris.hpp) and [`src/astro/ephemeris.cpp`](file:///home/arun/dev/nsa/src/astro/ephemeris.cpp):

| Symbol | Value | Units | Physical Meaning |
| :--- | :--- | :--- | :--- |
| $R_{\mathbb{C}}$ | $1737.4$ | $\text{km}$ | IAU / NASA LOLA reference spherical radius of the Moon |
| $I$ | $1.54242^\circ$ | $\text{deg}$ | Inclination of the mean lunar equator to the ecliptic (Cassini's 2nd Law) |
| $i_{\text{orb}}$ | $5.145396^\circ$ | $\text{deg}$ | Mean inclination of the Moon's orbit to the ecliptic |
| $S_0$ | $1361.0$ | $\text{W/m}^2$ | Total Solar Irradiance (Solar Constant) at $1\text{ AU}$ |
| $\text{AU}$ | $149{,}597{,}870.7$ | $\text{km}$ | Astronomical Unit (IAU 2012 exact definition) |
| $\alpha_{\odot,0}$ | $0.2666^\circ$ | $\text{deg}$ | Mean angular radius of the Solar disk at $1\text{ AU}$ ($\approx 0.533^\circ$ diameter) |
| $\alpha_{\oplus,0}$ | $0.9500^\circ$ | $\text{deg}$ | Mean angular radius of the Earth disk seen from the Moon ($\approx 1.90^\circ$ diameter) |
| $JD_{\text{J2000}}$ | $2451545.0$ | $\text{days}$ | Julian Date of the standard J2000.0 epoch (`2000-01-01 12:00:00 TT/UTC`) |

---

## 2. Time Systems & Julian Date Algorithms

**Source:** [`UtcDateTime::to_julian_date()`](file:///home/arun/dev/nsa/src/astro/ephemeris.cpp#L74-L87) and [`UtcDateTime::from_julian_date()`](file:///home/arun/dev/nsa/src/astro/ephemeris.cpp#L89-L127).

### 2.1 Forward Conversion: Gregorian UTC $(Y, M, D, h, m, s) \to JD$
Given year $Y$, month $M \in [1, 12]$, day $D \in [1, 31]$, and UTC time of day $(h, m, s)$:
1. If $M \le 2$, shift January and February to months $13$ and $14$ of the preceding year:
   $$Y' = \begin{cases} Y - 1 & \text{if } M \le 2 \\ Y & \text{if } M > 2 \end{cases}, \qquad M' = \begin{cases} M + 12 & \text{if } M \le 2 \\ M & \text{if } M > 2 \end{cases}$$
2. Compute the Gregorian century leap-year correction $B$:
   $$A = \left\lfloor \frac{Y'}{100} \right\rfloor, \qquad B = 2 - A + \left\lfloor \frac{A}{4} \right\rfloor$$
3. Compute the fractional day $f_D = \frac{h + (m + s/60)/60}{24}$ and Julian Date:
   $$JD = \lfloor 365.25(Y' + 4716) \rfloor + \lfloor 30.6001(M' + 1) \rfloor + D + f_D + B - 1524.5$$

### 2.2 Julian Centuries from J2000.0
All orbital polynomial series are parameterized by Julian centuries $T$ elapsed since J2000.0:
$$T = \frac{JD - 2451545.0}{36525.0}$$

---

## 3. Analytical Lunar Orbital Mechanics (Meeus / ELP-2000)

**Source:** [`EphemerisEngine::compute_state()`](file:///home/arun/dev/nsa/src/astro/ephemeris.cpp#L204-L258).

### 3.1 Fundamental Delaunay & Planetary Arguments
At epoch $T$, the six fundamental angles (wrapped to $[0^\circ, 360^\circ)$ via $\operatorname{fmod}$) are:
* **Moon's Mean Longitude ($L'$):**
  $$L' = 218.3164477^\circ + 481267.88123421^\circ T - 0.0015786^\circ T^2$$
* **Moon's Mean Elongation from the Sun ($D$, synodic period $29.530589\text{ d}$):**
  $$D = 297.8501921^\circ + 445267.1114034^\circ T - 0.0018819^\circ T^2$$
* **Sun's Mean Anomaly ($M$, anomalistic year $365.2596\text{ d}$):**
  $$M = 357.5291092^\circ + 35999.0502909^\circ T - 0.0001536^\circ T^2$$
* **Moon's Mean Anomaly ($M'$, anomalistic month $27.55455\text{ d}$):**
  $$M' = 134.9633964^\circ + 477198.8675055^\circ T + 0.0087414^\circ T^2$$
* **Moon's Argument of Latitude ($F$, draconic month $27.21222\text{ d}$):**
  $$F = 93.2720950^\circ + 483202.0175233^\circ T - 0.0036539^\circ T^2$$
* **Longitude of the Moon's Ascending Node ($\Omega$, nodal regression period $18.61\text{ yr}$):**
  $$\Omega = 125.0445479^\circ - 1934.1362891^\circ T + 0.0020754^\circ T^2$$

### 3.2 Geocentric Ecliptic Coordinates of the Moon $(\lambda_M, \beta_M, r_{\oplus\mathbb{C}})$
Incorporating the principal periodic perturbations (Equation of the Center, Evection, Variation, Annual Inequality, and Parallactic Terms from ELP-2000/82 / Meeus Ch. 47):

$$\begin{aligned}
\Delta\lambda_M &= +6.288774^\circ \sin(M') \\
                &\quad + 1.274027^\circ \sin(2D - M') \quad \text{(Evection)} \\
                &\quad + 0.658314^\circ \sin(2D) \quad \text{(Variation)} \\
                &\quad + 0.213618^\circ \sin(2M') \\
                &\quad - 0.185596^\circ \sin(M) \quad \text{(Annual Equation)} \\
                &\quad - 0.114336^\circ \sin(2F) \quad \text{(Reduction to Ecliptic)} \\
                &\quad + 0.058793^\circ \sin(2D - 2M') \\
                &\quad + 0.057066^\circ \sin(2D - M - M') \\
                &\quad + 0.053322^\circ \sin(2D + M')
\end{aligned}$$

$$\lambda_M = (L' + \Delta\lambda_M) \bmod 360^\circ$$

The Moon's geocentric ecliptic latitude $\beta_M$ is governed by its orbital inclination ($i_{\text{orb}} \approx 5.145^\circ$) and nodal perturbations:
$$\begin{aligned}
\beta_M &= +5.128122^\circ \sin(F) \\
        &\quad + 0.280602^\circ \sin(M' + F) \\
        &\quad + 0.277693^\circ \sin(M' - F) \\
        &\quad + 0.173237^\circ \sin(2D - F) \\
        &\quad + 0.055413^\circ \sin(2D + F - M') \\
        &\quad + 0.046271^\circ \sin(2D - F - M')
\end{aligned}$$

The instantaneous Earth–Moon center-to-center distance $r_{\oplus\mathbb{C}}$ (in $\text{km}$) is:
$$r_{\oplus\mathbb{C}} = 385000.56 - 20905.355\cos(M') - 3699.111\cos(2D - M') - 2955.968\cos(2D) - 569.925\cos(2M')$$

---

## 4. Cassini's Laws & Selenographic Libration (Sub-Earth & Sub-Solar Points)

**Source:** [`EphemerisEngine::compute_state()`](file:///home/arun/dev/nsa/src/astro/ephemeris.cpp#L260-L312).

The orientation of the Moon's body-fixed **Mean-Earth / Polar Axis (ME)** frame is governed by **Cassini's Three Laws**:
1. The Moon rotates eastward at a uniform angular rate equal to its mean sidereal orbital rate ($27.32166\text{ d}$).
2. The inclination $I$ between the mean lunar equator and the ecliptic plane is constant ($I = 1.54242^\circ$).
3. The normal to the lunar equator, the normal to the ecliptic, and the normal to the lunar orbit are coplanar; the ascending node of the lunar equator on the ecliptic coincides with the **descending node** of the lunar orbit ($\Omega + 180^\circ$).

### 4.1 Sub-Earth Point $(\phi_\oplus, \lambda_\oplus)$ — Optical & Physical Libration
Let $W = (\lambda_M - \Omega) \bmod 360^\circ$. Projecting the Earth–Moon line-of-sight vector through the lunar equatorial tilt $I$ yields:
$$\sin A = \sin W \cos\beta_M \cos I - \sin\beta_M \sin I, \qquad \cos A = \cos W \cos\beta_M$$
$$A = \operatorname{atan2}(\sin A, \cos A) \bmod 360^\circ$$

Including the primary physical libration terms $(\Delta\ell_{\text{phys}}, \Delta b_{\text{phys}})$ caused by Earth's gravitational torque on the Moon's triaxial inertia tensor:
$$\Delta\ell_{\text{phys}} = -0.0275^\circ \sin(M') + 0.0224^\circ \sin(2F), \qquad \Delta b_{\text{phys}} = -0.0246^\circ \sin(W)$$

The **Sub-Earth Selenographic Longitude ($\lambda_\oplus$)** and **Sub-Earth Selenographic Latitude ($\phi_\oplus$)** are:
$$\lambda_\oplus = \operatorname{wrap}_{\pm 180^\circ}(A - F + \Delta\ell_{\text{phys}}) \in [-7.9^\circ, +7.9^\circ]$$
$$\phi_\oplus = \arcsin\!\left(-\sin W \cos\beta_M \sin I - \sin\beta_M \cos I\right) + \Delta b_{\text{phys}} \in [-6.7^\circ, +6.7^\circ]$$

### 4.2 Sub-Solar Point $(\phi_\odot, \lambda_\odot)$
First, compute the Sun's geocentric true ecliptic longitude $\Theta_\odot$ and Earth–Sun distance $r_\odot$ (in $\text{AU}$):
$$L_\odot = (280.46646^\circ + 36000.76983^\circ T) \bmod 360^\circ$$
$$C_\odot = (1.914602^\circ - 0.004817^\circ T)\sin(M) + 0.019993^\circ\sin(2M) + 0.000289^\circ\sin(3M)$$
$$\Theta_\odot = (L_\odot + C_\odot) \bmod 360^\circ, \qquad r_\odot = 1.00014 - 0.01671\cos(M) - 0.00014\cos(2M)\text{ [AU]}$$

Accounting for the small Earth–Moon heliocentric parallax ratio $\epsilon = \frac{r_{\oplus\mathbb{C}}}{r_\odot \cdot \text{AU}} \approx 0.00257$:
$$\lambda_H = \Theta_\odot + 180^\circ + \frac{180^\circ}{\pi}\epsilon\cos(\beta_M)\sin(\Theta_\odot - \lambda_M), \qquad \beta_H = -\epsilon\beta_M$$

Setting $W_s = \lambda_H - \Omega$:
$$\sin A_s = \sin W_s \cos\beta_H \cos I - \sin\beta_H \sin I, \qquad \cos A_s = \cos W_s \cos\beta_H$$
$$A_s = \operatorname{atan2}(\sin A_s, \cos A_s) \bmod 360^\circ$$

The **Sub-Solar Selenographic Longitude ($\lambda_\odot$)** and **Sub-Solar Selenographic Latitude ($\phi_\odot$)** are:
$$\lambda_\odot = \operatorname{wrap}_{\pm 180^\circ}(A_s - F + 180^\circ) \in [-180^\circ, +180^\circ]$$
$$\phi_\odot = \arcsin\!\left(-\sin W_s \cos\beta_H \sin I - \sin\beta_H \cos I\right) \in [-1.543^\circ, +1.543^\circ]$$

---

## 5. Singularity-Free South Pole Topocentric Horizon Frame

**Source:** [`EphemerisEngine::subpoint_to_horizon()`](file:///home/arun/dev/nsa/src/astro/ephemeris.cpp#L156-L202).

### 5.1 Why Standard Geographic Azimuth Fails at the Pole
In a standard North-East-Up (NEU) frame, the "North" unit vector $\hat{\mathbf{n}}_{\text{geo}} = \frac{\partial \mathbf{p}}{\partial \phi} / \left\|\frac{\partial \mathbf{p}}{\partial \phi}\right\|$ points along the local meridian $\lambda$ toward the equator. At the South Pole ($\phi = -90^\circ$), $\hat{\mathbf{n}}_{\text{geo}}$ is undefined, and for two sites located a few kilometers apart at $\lambda = 0^\circ$ and $\lambda = 180^\circ$, their local azimuth origins are rotated by $180^\circ$ relative to each other.

### 5.2 3D Mean-Earth (ME) Cartesian Vector Formulation
Every coordinate $(\phi, \lambda, r)$ with radial distance $r$ from the Moon's center of mass maps to 3D Mean-Earth Cartesian space via:
$$\mathbf{r}(\phi, \lambda, r) = \begin{bmatrix} r \cos\phi \cos\lambda \\ r \cos\phi \sin\lambda \\ r \sin\phi \end{bmatrix}$$
where:
* $+X = \mathbf{r}(0^\circ, 0^\circ, 1)$ points directly toward **Mean Earth** ($0^\circ$ Prime Meridian).
* $+Y = \mathbf{r}(0^\circ, +90^\circ\text{E}, 1)$ points toward the **East Limb**.
* $+Z = \mathbf{r}(+90^\circ\text{N}, 0^\circ, 1)$ points along the **North Spin Axis** (so the South Pole is at $(0, 0, -R_{\mathbb{C}})$).

Given an observer at landing site $(\phi_{\text{site}}, \lambda_{\text{site}}, h_{\text{site}})$ with radial distance $r_{\text{site}} = R_{\mathbb{C}} + h_{\text{site}}$ and a target body (Sun or Earth) at sub-point $(\phi_{\text{target}}, \lambda_{\text{target}}, r_{\text{target}})$:
$$\mathbf{p}_{\text{site}} = \mathbf{r}(\phi_{\text{site}}, \lambda_{\text{site}}, r_{\text{site}}), \qquad \mathbf{p}_{\text{target}} = \mathbf{r}(\phi_{\text{target}}, \lambda_{\text{target}}, r_{\text{target}})$$

The exact topocentric line-of-sight vector (automatically incorporating **planetary parallax** and **observer altitude**) is:
$$\boldsymbol{\rho} = \mathbf{p}_{\text{target}} - \mathbf{p}_{\text{site}}, \qquad d_{\text{range}} = \|\boldsymbol{\rho}\|, \qquad \hat{\mathbf{l}} = \frac{\boldsymbol{\rho}}{\|\boldsymbol{\rho}\|}$$

### 5.3 Orthonormal South Pole Grid Tangent Basis $(\hat{\mathbf{n}}_{\text{grid}}, \hat{\mathbf{e}}_{\text{grid}}, \hat{\mathbf{u}})$
Let the local zenith (Up) unit normal be $\hat{\mathbf{u}} = \frac{\mathbf{p}_{\text{site}}}{\|\mathbf{p}_{\text{site}}\|}$. We construct the **Grid North (Earthward $0^\circ$ Meridian)** tangent vector $\hat{\mathbf{n}}_{\text{grid}}$ by Gram–Schmidt orthogonalization of $\hat{\mathbf{e}}_X = [1, 0, 0]^T$ against $\hat{\mathbf{u}}$:
$$\mathbf{n}_{\perp} = \hat{\mathbf{e}}_X - (\hat{\mathbf{e}}_X \cdot \hat{\mathbf{u}})\hat{\mathbf{u}}, \qquad \hat{\mathbf{n}}_{\text{grid}} = \frac{\mathbf{n}_{\perp}}{\|\mathbf{n}_{\perp}\|}$$
And the right-handed **Grid East ($+90^\circ\text{E}$)** tangent vector is:
$$\hat{\mathbf{e}}_{\text{grid}} = \hat{\mathbf{n}}_{\text{grid}} \times \hat{\mathbf{u}}$$
*(Verify at exact South Pole $\hat{\mathbf{u}} = [0, 0, -1]^T$: $\hat{\mathbf{n}}_{\text{grid}} = [1, 0, 0]^T$ and $\hat{\mathbf{e}}_{\text{grid}} = [1, 0, 0]^T \times [0, 0, -1]^T = [0, 1, 0]^T$ — completely smooth and nonsingular!)*

### 5.4 Topocentric Elevation and Azimuth
$$\theta_{\text{el}} = \arcsin\!\left(\operatorname{clamp}(\hat{\mathbf{l}} \cdot \hat{\mathbf{u}}, -1, 1)\right)$$
$$\text{Az} = \operatorname{atan2}\!\left(\hat{\mathbf{l}} \cdot \hat{\mathbf{e}}_{\text{grid}},\; \hat{\mathbf{l}} \cdot \hat{\mathbf{n}}_{\text{grid}}\right) \bmod 360^\circ$$

---

## 6. NASA PDS Polar Stereographic Projection & Bilinear LOLA DEM Sampling

**Source:** [`SouthPoleDEM::latlon_to_xy_km()`](file:///home/arun/dev/nsa/src/terrain/south_pole_dem.cpp#L71-L84) and [`SouthPoleDEM::sample_pds_lola_m()`](file:///home/arun/dev/nsa/src/terrain/south_pole_dem.cpp#L121-L150).

### 6.1 Conformal South Polar Stereographic Projection
Per the official NASA PDS catalog specification (`LDEM_75S_240M.LBL`), selenographic coordinates $(\phi, \lambda)$ in the south polar cap ($\phi \in [-90^\circ, -75^\circ]$) map onto the polar stereographic plane $(x_{\text{km}}, y_{\text{km}})$ via:
$$R_{\text{proj}}(\phi) = 2 R_{\mathbb{C}} \tan\!\left(\frac{90^\circ + \phi}{2}\right)$$
$$x_{\text{km}} = R_{\text{proj}}(\phi) \cos\lambda, \qquad y_{\text{km}} = R_{\text{proj}}(\phi) \sin\lambda$$

The inverse transformation from $(x_{\text{km}}, y_{\text{km}}) \to (\phi, \lambda)$ is:
$$R_{\text{proj}} = \sqrt{x_{\text{km}}^2 + y_{\text{km}}^2}, \qquad \phi = -90^\circ + 2\arctan\!\left(\frac{R_{\text{proj}}}{2 R_{\mathbb{C}}}\right), \qquad \lambda = \operatorname{atan2}(y_{\text{km}}, x_{\text{km}})$$

### 6.2 Affine Mapping to Binary Raster Indices `(LINE, SAMPLE)`
For `LDEM_75S_240M.IMG` ($N_{\text{lines}} = 3812$, $N_{\text{samples}} = 3812$, scale $\Delta s = 0.240\text{ km/px}$, projection center offset $C_0 = 1905.5\text{ px}$):
$$s_f = C_0 + \frac{y_{\text{km}}}{\Delta s}, \qquad l_f = C_0 - \frac{x_{\text{km}}}{\Delta s}$$

Let $s_0 = \lfloor s_f \rfloor$, $l_0 = \lfloor l_f \rfloor$, $s_1 = s_0 + 1$, $l_1 = l_0 + 1$, with fractional weights $t_s = s_f - s_0 \in [0, 1)$ and $t_l = l_f - l_0 \in [0, 1)$. Each signed 16-bit integer Digital Number $\text{DN}(l, s) \in \mathbb{Z}_{16}$ converts to height in meters relative to $R_{\mathbb{C}} = 1737.4\text{ km}$ via $h(l, s) = 0.5 \cdot \text{DN}(l, s)$. Sub-pixel bilinear interpolation yields:
$$h_{\text{DEM}}(x_{\text{km}}, y_{\text{km}}) = (1 - t_l)\Big[(1 - t_s)h(l_0, s_0) + t_s h(l_0, s_1)\Big] + t_l\Big[(1 - t_s)h(l_1, s_0) + t_s h(l_1, s_1)\Big]$$

### 6.3 Central-Difference Surface Normal Estimation
Using step $\epsilon = 0.25\text{ km}$, the local surface gradient and unit normal $\hat{\mathbf{n}}_{\text{surf}}$ are:
$$\frac{\partial z}{\partial x} \approx \frac{h_{\text{DEM}}(x + \epsilon, y) - h_{\text{DEM}}(x - \epsilon, y)}{2\epsilon}, \qquad \frac{\partial z}{\partial y} \approx \frac{h_{\text{DEM}}(x, y + \epsilon) - h_{\text{DEM}}(x, y - \epsilon)}{2\epsilon}$$
$$\hat{\mathbf{n}}_{\text{surf}} = \frac{\left[-\frac{\partial z}{\partial x},\; -\frac{\partial z}{\partial y},\; 1\right]^T}{\sqrt{\left(\frac{\partial z}{\partial x}\right)^2 + \left(\frac{\partial z}{\partial y}\right)^2 + 1}}$$
The local terrain slope hazard angle is $\theta_{\text{slope}} = \arccos(\hat{\mathbf{n}}_{\text{surf}} \cdot \hat{\mathbf{e}}_z)$.

---

## 7. Curved-Moon Spherical 360° Horizon Raycasting Algorithm

**Source:** [`SouthPoleDEM::compute_horizon_mask()`](file:///home/arun/dev/nsa/src/terrain/south_pole_dem.cpp#L359-L413).

At a landing site $(x_0, y_0)$ with ground elevation $h_0 = h_{\text{DEM}}(x_0, y_0)$ and solar/antenna mast height $h_{\text{mast}}$, the observer sits at planetary radius:
$$R_0 = R_{\mathbb{C}} + (h_0 + h_{\text{mast}}) \times 10^{-3}\text{ [km]}$$

We discretize the $360^\circ$ horizon into $K = 720$ azimuth bins ($\Delta\text{Az} = 0.5^\circ$, $\text{Az}_k = k \cdot \Delta\text{Az}$). For each azimuth ray with direction vector $\hat{\mathbf{d}}_k = [\cos\text{Az}_k,\; \sin\text{Az}_k]^T$:

```
Algorithm 1: Curved-Moon Spherical Horizon Raycaster
────────────────────────────────────────────────────────────────────────────────
Input:  Site position (x0, y0), observer radius R0 = R_moon + h0 + h_mast
Output: Horizon profile { (Az_k, theta_hz[k], d_obs[k]) } for k = 0 .. 719

1: for k = 0 to 719 do
2:     Az_k  <- k * 0.5 deg
3:     dir   <- (cos(Az_k), sin(Az_k))
4:     theta_max <- -2.5 deg
5:     d_best    <- 15.0 km
6:     d         <- 0.24 km
7:     while d <= 220.0 km do
8:         (tx, ty) <- (x0, y0) + d * dir
9:         R1       <- R_moon + sample_elevation_m(tx, ty) * 1e-3
10:        psi      <- d / R_moon                     // Subtended central angle (rad)
11:        dz_local <- R1 * cos(psi) - R0             // Vertical height above tangent plane
12:        dh_local <- R1 * sin(psi)                  // Horizontal distance along tangent plane
13:        theta    <- atan2(dz_local, dh_local)      // Exact spherical elevation angle
14:        if theta > theta_max then
15:            theta_max <- theta
16:            d_best    <- d
17:        end if
18:        d <- d + (0.24 if d < 15 else (0.48 if d < 60 else 0.96))
19:    end while
20:    theta_hz[k] <- theta_max
21:    d_obs[k]    <- d_best
22: end for
```

### Why Spherical Trigonometry Is Essential (Planetary Curvature Drop)
Expanding $\Delta z_{\text{local}} = R_1\cos(d/R_{\mathbb{C}}) - R_0$ as a second-order Taylor series for $d \ll R_{\mathbb{C}}$ gives:
$$\Delta z_{\text{local}} \approx (h_1 - h_0 - h_{\text{mast}}) - \underbrace{\frac{d^2}{2 R_{\mathbb{C}}}}_{\text{Curvature Drop}}$$
At $d = 100\text{ km}$, the curvature drop is $\frac{100^2}{2 \times 1737.4} = 2.878\text{ km}$; at $d = 200\text{ km}$, it is $11.51\text{ km}$! Neglecting lunar curvature would falsely make distant mountains appear $3\text{ km}–11\text{ km}$ taller than they actually are in the sky.

---

## 8. Finite Solar & Earth Disk Penumbral Grazing Geometry

**Source:** [`EphemerisEngine::compute_solar_disk_fraction()`](file:///home/arun/dev/nsa/src/astro/ephemeris.cpp#L331-L348).

Because the Sun moves nearly horizontally along polar mountain ridges, treating the Sun as a mathematical point source introduces artificial step discontinuities. Instead, we model the Sun as a uniform circular disk of angular radius:
$$\alpha_\odot(r_\odot) = \frac{0.2666^\circ}{r_\odot\text{ [AU]}}$$

Let $\theta_\odot$ be the topocentric elevation of the center of the Sun, and let $\theta_{\text{hz}}(\text{Az}_\odot)$ be the linearly interpolated terrain horizon elevation at the Sun's azimuth. Define the normalized signed clearance parameter $u$:
$$u = \frac{\theta_\odot - \theta_{\text{hz}}(\text{Az}_\odot)}{\alpha_\odot}$$

* If $u \le -1$: The entire solar disk is below the ridge (**Umbra**, $f_\odot = 0$).
* If $u \ge +1$: The entire solar disk is above the ridge (**Full Sunlight**, $f_\odot = 1$).
* If $-1 < u < +1$: The terrain horizon chord slices the circular solar disk at signed height $u$ (**Penumbra**). Integrating the area of the circular segment above $-u$ on a unit disk yields:
  $$f_\odot(u) = \frac{1}{\pi}\int_{-u}^{1} 2\sqrt{1 - y^2}\,dy = \frac{1}{2} + \frac{u\sqrt{1 - u^2} + \arcsin(u)}{\pi} \in (0, 1)$$

The exact same circular-segment equation is applied with $\alpha_\oplus = 0.95^\circ$ for the Earth disk visibility fraction $f_\oplus(u)$.

---

## 9. Solar Array Power, Battery ODE Integration & RF Link Budget

**Source:** [`MissionAnalyzer::analyze_site()`](file:///home/arun/dev/nsa/src/mission/mission_analyzer.cpp#L10-L202).

### 9.1 Solar Irradiance & Array Geometry Incidence Factor ($\eta_{\text{geom}}$)
Given top-of-atmosphere solar irradiance $\Phi_{\text{TOA}} = \frac{S_0}{r_\odot^2}$ and visible disk fraction $f_\odot$, the effective irradiance hitting the lander's solar array is $\Phi_{\text{eff}} = \Phi_{\text{TOA}} \cdot f_\odot \cdot \eta_{\text{geom}}$, where $\eta_{\text{geom}}$ depends on the array mounting geometry:
1. **2-Axis Sun-Tracking Vertical Mast:** $\eta_{\text{geom}} = 1.0$.
2. **Omnidirectional Cylindrical Vertical Mast:** A vertical cylinder of projected area $A$ has cross-sectional area $\frac{2}{\pi}A\cos\theta_\odot$ normal to grazing rays:
   $$\eta_{\text{geom}} = \frac{2}{\pi}\max(0, \cos\theta_\odot) \approx 0.6366\cos\theta_\odot$$
3. **Flat Horizontal Deck:** Proportional to $\sin\theta_\odot$:
   $$\eta_{\text{geom}} = \max(0, \sin\theta_\odot)$$
   *(At $\theta_\odot = 1.5^\circ$, $\sin(1.5^\circ) = 0.0262$, proving mathematically why polar landers require vertical solar masts rather than horizontal deck panels.)*

### 9.2 Electrical Power & Battery State-of-Charge (SoC) Integration
For solar array area $A_{\text{array}}$ ($\text{m}^2$) and photovoltaic conversion efficiency $\eta_{\text{PV}}$, generated electrical power (in $\text{kW}$) is:
$$P_{\text{gen}}(t) = 10^{-3} \cdot \Phi_{\text{eff}}(t) \cdot A_{\text{array}} \cdot \eta_{\text{PV}}$$

Given continuous lander housekeeping/science power load $P_{\text{load}}$ ($\text{kW}$) and rechargeable battery capacity $E_{\text{cap}}$ ($\text{kWh}$), battery stored energy $E_{\text{bat}}(t)$ is integrated across each time step $\Delta t$ (in hours) with saturation clamping at $[0, E_{\text{cap}}]$:
$$E_{\text{bat}}(t + \Delta t) = \min\!\Big(E_{\text{cap}},\; \max\!\big(0,\; E_{\text{bat}}(t) + [P_{\text{gen}}(t) - P_{\text{load}}]\Delta t\big)\Big)$$
$$\text{SoC}(t) = 100\% \times \frac{E_{\text{bat}}(t)}{E_{\text{cap}}}$$

### 9.3 Direct-to-Earth (DTE) Free-Space Path Loss (FSPL)
For carrier frequency $f_{\text{GHz}}$ ($8.4\text{ GHz}$ X-Band or $26.0\text{ GHz}$ Ka-Band) and topocentric Earth range $d_{\oplus}$ ($\text{km}$):
$$\text{FSPL}_{\text{dB}} = 20\log_{10}(d_\oplus) + 20\log_{10}(f_{\text{GHz}}) + 92.45\text{ [dB]}$$

### 9.4 Multi-Objective Composite Mission Suitability Score
Let $S_{\text{sun}} \in [0, 100]$ be the percentage of time steps with $f_\odot \ge 0.10$, $S_{\text{DTE}} \in [0, 100]$ be the percentage of time steps with $\theta_\oplus - \theta_{\text{hz}}(\text{Az}_\oplus) \ge \Delta\theta_{\text{min}}$, and $T_{\text{dark,max}}$ be the longest continuous darkness duration in hours. Define the exponential battery survival sub-score:
$$S_{\text{surv}} = 100 \cdot \exp\!\left(-\frac{T_{\text{dark,max}}}{120\text{ hrs}}\right)$$
Given user weights $(w_{\text{sun}}, w_{\text{DTE}}, w_{\text{surv}})$, the composite mission score is:
$$\text{Score} = \frac{w_{\text{sun}} S_{\text{sun}} + w_{\text{DTE}} S_{\text{DTE}} + w_{\text{surv}} S_{\text{surv}}}{w_{\text{sun}} + w_{\text{DTE}} + w_{\text{surv}}} \in [0, 100]$$

---

## 10. Real-Time GPU Heightmap Shadow Raymarching & 3D Surface Unprojection

**Source:** [`src/render/terrain_renderer.cpp`](file:///home/arun/dev/nsa/src/render/terrain_renderer.cpp#L118-L246).

### 10.1 Per-Fragment Heightmap Shadow Raymarching (`kTerrainFS`)
Standard shadow mapping (rendering depth from the light's perspective) suffers from severe perspective aliasing ("peter-panning" and jagged shadow acne) when the light source is at a $0.5^\circ–2^\circ$ grazing angle across a $320\text{ km}$ terrain expanse.

Instead, we upload a $1024 \times 1024$ `GL_R32F` floating-point elevation texture `u_HeightMap` covering $[-160\text{ km}, +160\text{ km}]$ to the GPU. For every screen fragment at surface position $\mathbf{p}_{\text{km}} = (x, y, z)$ and unit 3D Sun direction $\hat{\mathbf{s}} = (s_x, s_y, s_z)$:
1. Compute the horizontal ray direction $\hat{\mathbf{h}} = \frac{(s_x, s_y)}{\sqrt{s_x^2 + s_y^2}}$ and tangent of the solar elevation $\tan\theta_\odot = \frac{s_z}{\sqrt{s_x^2 + s_y^2}}$.
2. March $42$ adaptive steps ($d \in [0.65\text{ km}, 135\text{ km}]$) across the heightmap:
   $$\mathbf{q}_{xy}(d) = \mathbf{p}_{xy} + d\,\hat{\mathbf{h}}, \qquad \mathbf{uv}(d) = \frac{\mathbf{q}_{xy}(d) + (160, 160)}{320}$$
   $$z_{\text{terrain}}(d) = 10^{-3} \cdot \operatorname{texture}(\texttt{u\_HeightMap},\; \mathbf{uv}(d)).r$$
3. Compute the ray height above the curved lunar datum at distance $d$:
   $$z_{\text{ray}}(d) = z + d\tan\theta_\odot + \frac{d^2}{2 R_{\mathbb{C}}}$$
4. Track the minimum angular clearance margin across all steps:
   $$\delta_{\min} = \min_{d} \left[\frac{180^\circ}{\pi} \operatorname{atan2}\!\big(z_{\text{ray}}(d) - z_{\text{terrain}}(d),\; d\big)\right]$$
5. Apply Hermite `smoothstep` interpolation across the solar angular radius ($\pm 0.27^\circ$) to render physically accurate soft penumbral shadow boundaries at 60 FPS:
   $$\text{ShadowFactor} = \operatorname{smoothstep}(-0.27^\circ, +0.27^\circ, \delta_{\min}) \in [0, 1]$$
