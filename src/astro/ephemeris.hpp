#pragma once

#include <cmath>
#include <cstdint>
#include <expected>
#include <numbers>
#include <string>
#include <string_view>
#include <vector>

namespace lunar::astro {

inline constexpr double kDegToRad = std::numbers::pi / 180.0;
inline constexpr double kRadToDeg = 180.0 / std::numbers::pi;
inline constexpr double kLunarRadiusKm = 1737.4;
inline constexpr double kSolarConstantWm2 = 1361.0;
inline constexpr double kSolarAngularRadiusDeg = 0.2666; // ~0.533 deg diameter
inline constexpr double kEarthAngularRadiusDeg = 0.9500; // ~1.90 deg diameter from Moon

struct UtcDateTime {
    int year = 2026;
    int month = 11;
    int day = 14;
    int hour = 12;
    int minute = 0;
    double second = 0.0;

    [[nodiscard]] double to_julian_date() const noexcept;
    [[nodiscard]] static UtcDateTime from_julian_date(double jd) noexcept;
    [[nodiscard]] std::string to_iso_string() const;
    [[nodiscard]] std::string to_compact_date() const;
    [[nodiscard]] static std::expected<UtcDateTime, std::string> parse_iso(std::string_view str);
};

// Selenographic coordinates (Mean Earth / Polar Axis ME frame)
struct SelenographicCoord {
    double lat_deg = -89.5; // -90 at South Pole
    double lon_deg = 0.0;   // 0 deg = Mean Sub-Earth meridian, +East
    double alt_m = 0.0;     // Elevation relative to 1737.4 km sphere
};

// Topocentric horizontal coordinates at a lunar surface site
struct HorizonCoord {
    // Azimuth convention at South Pole / Lunar Surface:
    // 0 deg = Toward 0 deg Longitude (Mean Earthward direction / Grid North)
    // 90 deg = Toward +90 deg East Longitude (Grid East)
    // 180 deg = Toward 180 deg Farside (Grid South)
    // 270 deg = Toward -90 deg West Longitude (Grid West)
    double azimuth_deg = 0.0;
    double elevation_deg = 0.0;
    double range_km = 0.0;
};

struct EphemerisState {
    double julian_date = 0.0;

    // Sub-solar point on the Moon
    double sub_solar_lat_deg = 0.0;
    double sub_solar_lon_deg = 0.0;
    double sun_distance_au = 1.0;

    // Sub-Earth point on the Moon (optical + physical libration)
    double sub_earth_lat_deg = 0.0;
    double sub_earth_lon_deg = 0.0;
    double earth_distance_km = 384400.0;

    // Topocentric coordinates observed from the target landing site
    HorizonCoord sun_horizon{};
    HorizonCoord earth_horizon{};

    // Free-Space Path Loss (dB) at X-band (8.4 GHz) and Ka-band (26 GHz)
    double dte_fspl_xband_db = 0.0;
    double dte_fspl_kaband_db = 0.0;
};

class EphemerisEngine {
public:
    // Compute global sub-solar and sub-Earth state at Julian Date
    [[nodiscard]] static EphemerisState compute_state(double jd, const SelenographicCoord& site) noexcept;

    // Convert a target body's selenographic sub-point & distance to topocentric Az/El at a site
    [[nodiscard]] static HorizonCoord subpoint_to_horizon(
        const SelenographicCoord& site,
        double target_sub_lat_deg,
        double target_sub_lon_deg,
        double target_distance_km
    ) noexcept;

    // Compute fraction of the solar disk [0.0, 1.0] visible above local terrain horizon elevation
    [[nodiscard]] static double compute_solar_disk_fraction(
        double sun_center_el_deg,
        double terrain_horizon_el_deg,
        double sun_distance_au = 1.0
    ) noexcept;

    // Compute fraction of Earth disk [0.0, 1.0] visible above local terrain horizon
    [[nodiscard]] static double compute_earth_disk_fraction(
        double earth_center_el_deg,
        double terrain_horizon_el_deg
    ) noexcept;
};

} // namespace lunar::astro
