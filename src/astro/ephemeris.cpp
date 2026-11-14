#include "astro/ephemeris.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <format>

namespace lunar::astro {

namespace {

constexpr double wrap_deg_360(double deg) noexcept {
    double r = std::fmod(deg, 360.0);
    if (r < 0.0) {
        r += 360.0;
    }
    return r;
}

constexpr double wrap_deg_pm180(double deg) noexcept {
    double r = std::fmod(deg + 180.0, 360.0);
    if (r < 0.0) {
        r += 360.0;
    }
    return r - 180.0;
}

struct Vec3 {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;

    constexpr Vec3 operator+(const Vec3& o) const noexcept { return {x + o.x, y + o.y, z + o.z}; }
    constexpr Vec3 operator-(const Vec3& o) const noexcept { return {x - o.x, y - o.y, z - o.z}; }
    constexpr Vec3 operator*(double s) const noexcept { return {x * s, y * s, z * s}; }

    [[nodiscard]] constexpr double dot(const Vec3& o) const noexcept {
        return x * o.x + y * o.y + z * o.z;
    }

    [[nodiscard]] constexpr Vec3 cross(const Vec3& o) const noexcept {
        return {
            y * o.z - z * o.y,
            z * o.x - x * o.z,
            x * o.y - y * o.x
        };
    }

    [[nodiscard]] double norm() const noexcept {
        return std::sqrt(x * x + y * y + z * z);
    }

    [[nodiscard]] Vec3 normalized() const noexcept {
        const double n = norm();
        if (n < 1e-15) return {1.0, 0.0, 0.0};
        return {x / n, y / n, z / n};
    }
};

// Convert Selenographic (lat, lon, radius_km) to Mean-Earth (ME) Cartesian [km]
// +X: (lat=0, lon=0) towards Mean Earth
// +Y: (lat=0, lon=+90E)
// +Z: (lat=+90N)
Vec3 selenographic_to_cartesian(double lat_deg, double lon_deg, double radius_km) noexcept {
    const double lat = lat_deg * kDegToRad;
    const double lon = lon_deg * kDegToRad;
    const double clat = std::cos(lat);
    return {
        radius_km * clat * std::cos(lon),
        radius_km * clat * std::sin(lon),
        radius_km * std::sin(lat)
    };
}

} // namespace

double UtcDateTime::to_julian_date() const noexcept {
    int y = year;
    int m = month;
    if (m <= 2) {
        y -= 1;
        m += 12;
    }
    const int A = y / 100;
    const int B = 2 - A + (A / 4);
    const double day_fraction = (hour + (minute + second / 60.0) / 60.0) / 24.0;
    return std::floor(365.25 * (y + 4716))
         + std::floor(30.6001 * (m + 1))
         + day + day_fraction + B - 1524.5;
}

UtcDateTime UtcDateTime::from_julian_date(double jd) noexcept {
    const double jd_shifted = jd + 0.5;
    const long Z = static_cast<long>(std::floor(jd_shifted));
    const double F = jd_shifted - static_cast<double>(Z);

    long A = Z;
    if (Z >= 2299161L) {
        const long alpha = static_cast<long>(std::floor((Z - 1867216.25) / 36524.25));
        A = Z + 1 + alpha - (alpha / 4);
    }

    const long B = A + 1524;
    const long C = static_cast<long>(std::floor((B - 122.1) / 365.25));
    const long D = static_cast<long>(std::floor(365.25 * C));
    const long E = static_cast<long>(std::floor((B - D) / 30.6001));

    const int day = static_cast<int>(B - D - static_cast<long>(std::floor(30.6001 * E)));
    const int month = static_cast<int>((E < 14) ? (E - 1) : (E - 13));
    const int year = static_cast<int>((month > 2) ? (C - 4716) : (C - 4715));

    double total_hours = F * 24.0;
    int hour = static_cast<int>(std::floor(total_hours));
    double rem_min = (total_hours - hour) * 60.0;
    int minute = static_cast<int>(std::floor(rem_min));
    double second = (rem_min - minute) * 60.0;

    if (second >= 59.999) {
        second = 0.0;
        minute += 1;
    }
    if (minute >= 60) {
        minute -= 60;
        hour += 1;
    }
    return UtcDateTime{year, month, day, hour, minute, second};
}

std::string UtcDateTime::to_iso_string() const {
    return std::format("{:04d}-{:02d}-{:02d} {:02d}:{:02d} UTC", year, month, day, hour, minute);
}

std::string UtcDateTime::to_compact_date() const {
    return std::format("{:04d}-{:02d}-{:02d}", year, month, day);
}

std::expected<UtcDateTime, std::string> UtcDateTime::parse_iso(std::string_view str) {
    UtcDateTime dt{};
    int y = 0, m = 0, d = 0, hh = 0, mm = 0;
    std::string s(str);
    int matched = std::sscanf(s.c_str(), "%d-%d-%d %d:%d", &y, &m, &d, &hh, &mm);
    if (matched < 3) {
        matched = std::sscanf(s.c_str(), "%d-%d-%dT%d:%d", &y, &m, &d, &hh, &mm);
    }
    if (matched < 3) {
        return std::unexpected("Expected format YYYY-MM-DD [HH:MM]");
    }
    if (y < 1950 || y > 2100 || m < 1 || m > 12 || d < 1 || d > 31) {
        return std::unexpected("Date out of valid range (1950-2100)");
    }
    dt.year = y;
    dt.month = m;
    dt.day = d;
    dt.hour = (matched >= 4) ? std::clamp(hh, 0, 23) : 0;
    dt.minute = (matched >= 5) ? std::clamp(mm, 0, 59) : 0;
    dt.second = 0.0;
    return dt;
}

HorizonCoord EphemerisEngine::subpoint_to_horizon(
    const SelenographicCoord& site,
    double target_sub_lat_deg,
    double target_sub_lon_deg,
    double target_distance_km
) noexcept {
    const double site_r_km = kLunarRadiusKm + (site.alt_m * 1e-3);
    const Vec3 site_pos = selenographic_to_cartesian(site.lat_deg, site.lon_deg, site_r_km);
    const Vec3 target_pos = selenographic_to_cartesian(target_sub_lat_deg, target_sub_lon_deg, target_distance_km);

    const Vec3 rel = target_pos - site_pos;
    const double range_km = rel.norm();
    const Vec3 los = rel.normalized();

    // Local surface normal (Up vector)
    const Vec3 up = site_pos.normalized();

    // South Pole Grid-Aligned Local Tangent Frame:
    // Project +X (Earthward 0 deg meridian) onto local tangent plane for Azimuth = 0 deg (Grid North / Earthward).
    // Project +Y (+90E meridian) onto local tangent plane for Azimuth = 90 deg (Grid East).
    Vec3 ref_earthward{1.0, 0.0, 0.0};
    Vec3 north_grid = ref_earthward - up * ref_earthward.dot(up);
    if (north_grid.norm() < 1e-9) {
        north_grid = Vec3{0.0, 0.0, 1.0};
    } else {
        north_grid = north_grid.normalized();
    }
    // Right-handed East vector when looking down on the South Pole:
    // At South Pole (up = [0, 0, -1], north_grid = [1, 0, 0]):
    // east_grid = [0, 1, 0] (+90E direction) = north_grid.cross(up)
    const Vec3 east_grid = north_grid.cross(up).normalized();

    const double sin_el = std::clamp(los.dot(up), -1.0, 1.0);
    const double el_deg = std::asin(sin_el) * kRadToDeg;

    const double n_comp = los.dot(north_grid);
    const double e_comp = los.dot(east_grid);
    const double az_deg = wrap_deg_360(std::atan2(e_comp, n_comp) * kRadToDeg);

    return HorizonCoord{
        .azimuth_deg = az_deg,
        .elevation_deg = el_deg,
        .range_km = range_km
    };
}

EphemerisState EphemerisEngine::compute_state(double jd, const SelenographicCoord& site) noexcept {
    // Julian centuries from J2000.0 (JD 2451545.0)
    const double T = (jd - 2451545.0) / 36525.0;

    // Fundamental arguments (Meeus Ch. 47 & 53, degrees)
    // Mean longitude of the Moon
    const double L_prime = wrap_deg_360(218.3164477 + 481267.88123421 * T - 0.0015786 * T * T);
    // Mean elongation of the Moon
    const double D = wrap_deg_360(297.8501921 + 445267.1114034 * T - 0.0018819 * T * T);
    // Sun's mean anomaly
    const double M = wrap_deg_360(357.5291092 + 35999.0502909 * T - 0.0001536 * T * T);
    // Moon's mean anomaly
    const double M_prime = wrap_deg_360(134.9633964 + 477198.8675055 * T + 0.0087414 * T * T);
    // Moon's argument of latitude (mean distance from ascending node)
    const double F = wrap_deg_360(93.2720950 + 483202.0175233 * T - 0.0036539 * T * T);
    // Longitude of Moon's ascending node
    const double Omega = wrap_deg_360(125.0445479 - 1934.1362891 * T + 0.0020754 * T * T);

    const double Dr = D * kDegToRad;
    const double Mr = M * kDegToRad;
    const double Mpr = M_prime * kDegToRad;
    const double Fr = F * kDegToRad;

    // Geocentric ecliptic longitude perturbations of the Moon (dominant terms)
    const double d_lon_deg =
        + 6.288774 * std::sin(Mpr)
        + 1.274027 * std::sin(2.0 * Dr - Mpr)
        + 0.658314 * std::sin(2.0 * Dr)
        + 0.213618 * std::sin(2.0 * Mpr)
        - 0.185596 * std::sin(Mr)
        - 0.114336 * std::sin(2.0 * Fr)
        + 0.058793 * std::sin(2.0 * Dr - 2.0 * Mpr)
        + 0.057066 * std::sin(2.0 * Dr - Mr - Mpr)
        + 0.053322 * std::sin(2.0 * Dr + Mpr);

    // Geocentric ecliptic latitude of the Moon
    const double moon_ecl_lat_deg =
        + 5.128122 * std::sin(Fr)
        + 0.280602 * std::sin(Mpr + Fr)
        + 0.277693 * std::sin(Mpr - Fr)
        + 0.173237 * std::sin(2.0 * Dr - Fr)
        + 0.055413 * std::sin(2.0 * Dr + Fr - Mpr)
        + 0.046271 * std::sin(2.0 * Dr - Fr - Mpr);

    // Earth-Moon distance in km
    const double earth_dist_km =
        385000.56
        - 20905.355 * std::cos(Mpr)
        - 3699.111 * std::cos(2.0 * Dr - Mpr)
        - 2955.968 * std::cos(2.0 * Dr)
        - 569.925 * std::cos(2.0 * Mpr);

    const double moon_ecl_lon_deg = wrap_deg_360(L_prime + d_lon_deg);

    // Optical libration of the Moon (Meeus Ch. 53, IAU lunar equator inclination I = 1.54242 deg)
    constexpr double I_deg = 1.54242;
    constexpr double I_rad = I_deg * kDegToRad;

    const double W_deg = wrap_deg_360(moon_ecl_lon_deg - Omega);
    const double W_rad = W_deg * kDegToRad;
    const double beta_rad = moon_ecl_lat_deg * kDegToRad;

    const double sin_A = std::sin(W_rad) * std::cos(beta_rad) * std::cos(I_rad)
                       - std::sin(beta_rad) * std::sin(I_rad);
    const double cos_A = std::cos(W_rad) * std::cos(beta_rad);
    const double A_deg = wrap_deg_360(std::atan2(sin_A, cos_A) * kRadToDeg);

    // Optical libration in longitude (l') and latitude (b') -> Sub-Earth Selenographic coords
    // Include small physical libration terms
    const double phys_lon_deg = -0.0275 * std::sin(Mpr) + 0.0224 * std::sin(2.0 * Fr);
    const double phys_lat_deg = -0.0246 * std::sin(W_rad);

    const double sub_earth_lon_deg = wrap_deg_pm180(A_deg - F + phys_lon_deg);
    const double sin_b_prime = -std::sin(W_rad) * std::cos(beta_rad) * std::sin(I_rad)
                               - std::sin(beta_rad) * std::cos(I_rad);
    const double sub_earth_lat_deg = std::asin(std::clamp(sin_b_prime, -1.0, 1.0)) * kRadToDeg + phys_lat_deg;

    // Heliocentric / Geocentric Sun position for Sub-Solar selenographic coordinates
    const double sun_mean_lon_deg = wrap_deg_360(280.46646 + 36000.76983 * T);
    const double sun_eq_center_deg =
        (1.914602 - 0.004817 * T) * std::sin(Mr)
        + 0.019993 * std::sin(2.0 * Mr)
        + 0.000289 * std::sin(3.0 * Mr);
    const double sun_true_lon_deg = wrap_deg_360(sun_mean_lon_deg + sun_eq_center_deg);
    const double sun_dist_au = 1.00014 - 0.01671 * std::cos(Mr) - 0.00014 * std::cos(2.0 * Mr);

    // Selenocentric ecliptic coordinates of the Sun
    const double earth_moon_ratio = earth_dist_km / (sun_dist_au * 149597870.7);
    const double sun_sel_lon_deg = wrap_deg_360(
        sun_true_lon_deg + 180.0
        + earth_moon_ratio * kRadToDeg * std::cos(beta_rad) * std::sin((sun_true_lon_deg - moon_ecl_lon_deg) * kDegToRad)
    );
    const double sun_sel_lat_deg = -earth_moon_ratio * moon_ecl_lat_deg;

    const double Ws_rad = (sun_sel_lon_deg - Omega) * kDegToRad;
    const double betas_rad = sun_sel_lat_deg * kDegToRad;

    const double sin_As = std::sin(Ws_rad) * std::cos(betas_rad) * std::cos(I_rad)
                        - std::sin(betas_rad) * std::sin(I_rad);
    const double cos_As = std::cos(Ws_rad) * std::cos(betas_rad);
    const double As_deg = wrap_deg_360(std::atan2(sin_As, cos_As) * kRadToDeg);

    const double sub_solar_lon_deg = wrap_deg_pm180(As_deg - F + 180.0);
    const double sin_bs = -std::sin(Ws_rad) * std::cos(betas_rad) * std::sin(I_rad)
                          - std::sin(betas_rad) * std::cos(I_rad);
    const double sub_solar_lat_deg = std::asin(std::clamp(sin_bs, -1.0, 1.0)) * kRadToDeg;

    const double sun_dist_km = sun_dist_au * 149597870.7;

    const HorizonCoord sun_hz = subpoint_to_horizon(site, sub_solar_lat_deg, sub_solar_lon_deg, sun_dist_km);
    const HorizonCoord earth_hz = subpoint_to_horizon(site, sub_earth_lat_deg, sub_earth_lon_deg, earth_dist_km);

    // Free-Space Path Loss (FSPL): 20*log10(d_km) + 20*log10(f_GHz) + 92.45
    const double log_d = 20.0 * std::log10(std::max(1.0, earth_hz.range_km));
    const double fspl_xband = log_d + 20.0 * std::log10(8.4) + 92.45;
    const double fspl_kaband = log_d + 20.0 * std::log10(26.0) + 92.45;

    return EphemerisState{
        .julian_date = jd,
        .sub_solar_lat_deg = sub_solar_lat_deg,
        .sub_solar_lon_deg = sub_solar_lon_deg,
        .sun_distance_au = sun_dist_au,
        .sub_earth_lat_deg = sub_earth_lat_deg,
        .sub_earth_lon_deg = sub_earth_lon_deg,
        .earth_distance_km = earth_dist_km,
        .sun_horizon = sun_hz,
        .earth_horizon = earth_hz,
        .dte_fspl_xband_db = fspl_xband,
        .dte_fspl_kaband_db = fspl_kaband
    };
}

double EphemerisEngine::compute_solar_disk_fraction(
    double sun_center_el_deg,
    double terrain_horizon_el_deg,
    double sun_distance_au
) noexcept {
    const double r_deg = kSolarAngularRadiusDeg / std::max(0.95, sun_distance_au);
    const double delta = sun_center_el_deg - terrain_horizon_el_deg;
    if (delta <= -r_deg) {
        return 0.0; // Completely occluded (umbra)
    }
    if (delta >= r_deg) {
        return 1.0; // Full solar disk visible
    }
    // Exact circular disk segment visibility fraction in penumbra
    const double u = std::clamp(delta / r_deg, -1.0, 1.0);
    const double visible_area_ratio =
        0.5 + (u * std::sqrt(std::max(0.0, 1.0 - u * u)) + std::asin(u)) / std::numbers::pi;
    return std::clamp(visible_area_ratio, 0.0, 1.0);
}

double EphemerisEngine::compute_earth_disk_fraction(
    double earth_center_el_deg,
    double terrain_horizon_el_deg
) noexcept {
    const double r_deg = kEarthAngularRadiusDeg;
    const double delta = earth_center_el_deg - terrain_horizon_el_deg;
    if (delta <= -r_deg) return 0.0;
    if (delta >= r_deg) return 1.0;
    const double u = std::clamp(delta / r_deg, -1.0, 1.0);
    return std::clamp(
        0.5 + (u * std::sqrt(std::max(0.0, 1.0 - u * u)) + std::asin(u)) / std::numbers::pi,
        0.0, 1.0
    );
}

} // namespace lunar::astro
