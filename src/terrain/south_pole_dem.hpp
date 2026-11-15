#pragma once

#include "astro/ephemeris.hpp"

#include <array>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace lunar::terrain {

inline constexpr int kHorizonBins = 720; // 0.5 deg per bin across 360 deg
inline constexpr double kHorizonStepDeg = 360.0 / static_cast<double>(kHorizonBins);

struct HorizonSample {
    double azimuth_deg = 0.0;
    double elevation_deg = 0.0;
    double obstacle_distance_km = 0.0;
};

struct HorizonMask {
    std::array<HorizonSample, kHorizonBins> samples{};

    // Interpolate terrain horizon elevation at arbitrary azimuth [0, 360)
    [[nodiscard]] double elevation_at_azimuth(double az_deg) const noexcept;
    [[nodiscard]] double distance_at_azimuth(double az_deg) const noexcept;
    [[nodiscard]] double max_elevation_deg() const noexcept;
    [[nodiscard]] double min_elevation_deg() const noexcept;
    [[nodiscard]] double mean_elevation_deg() const noexcept;
};

struct LandingSite {
    std::string id;
    std::string name;
    std::string region_category; // e.g., "Artemis III Candidate", "PSR Reference", "Custom Site"
    std::string description;
    std::string science_value;
    std::string engineering_notes;
    astro::SelenographicCoord coord{};
    double mast_height_m = 2.5; // Solar array / antenna height above local ground
    HorizonMask horizon{};
};

struct NamedFeature {
    std::string name;
    std::string type; // "Crater" or "Massif"
    double lat_deg = 0.0;
    double lon_deg = 0.0;
    double x_km = 0.0;
    double y_km = 0.0;
    double radius_km = 0.0;
};

class SouthPoleDEM {
public:
    SouthPoleDEM();

    // True if backed by official NASA LRO LOLA PDS binary DEM (.IMG)
    [[nodiscard]] bool using_real_lola_data() const noexcept { return using_real_lola_; }
    [[nodiscard]] const std::string& data_source_label() const noexcept { return data_source_label_; }

    // Sample terrain elevation (meters relative to 1737.4 km sphere) at Polar Stereographic (x_km, y_km)
    // Convention: (0,0) = South Pole (-90 deg lat)
    // +x_km = along 0 deg longitude (Earthward)
    // +y_km = along +90 deg East longitude
    [[nodiscard]] double sample_elevation_m(double x_km, double y_km) const noexcept;

    // Sample surface normal in Polar Stereographic (nx, ny, nz)
    [[nodiscard]] std::array<float, 3> sample_normal(double x_km, double y_km) const noexcept;

    // Exact NASA PDS Polar Stereographic conversions between Selenographic (lat, lon) and (x_km, y_km)
    [[nodiscard]] static std::pair<double, double> latlon_to_xy_km(double lat_deg, double lon_deg) noexcept;
    [[nodiscard]] static std::pair<double, double> xy_km_to_latlon(double x_km, double y_km) noexcept;

    // Raycast 360-degree horizon mask for a given site coordinate and observer height above ground
    [[nodiscard]] HorizonMask compute_horizon_mask(
        const astro::SelenographicCoord& coord,
        double observer_height_m = 2.5
    ) const noexcept;

    // Fast single-azimuth horizon raycast at Polar Stereographic (x_km, y_km)
    [[nodiscard]] double compute_horizon_at_azimuth(
        double site_x_km,
        double site_y_km,
        double observer_height_m,
        double az_deg
    ) const noexcept;

    // Check line-of-sight between two surface points (e.g., Base Lander Relay to EVA Rover)
    [[nodiscard]] bool has_surface_line_of_sight(
        double x0_km,
        double y0_km,
        double mast0_m,
        double x1_km,
        double y1_km,
        double mast1_m
    ) const noexcept;

    // Access curated Artemis III & South Pole sites (with precomputed raycasted horizon masks)
    [[nodiscard]] const std::vector<LandingSite>& sites() const noexcept { return sites_; }
    [[nodiscard]] std::vector<LandingSite>& sites_mutable() noexcept { return sites_; }

    // Create a new site at arbitrary (lat_deg, lon_deg) and raycast its horizon
    [[nodiscard]] LandingSite create_site_at_latlon(
        std::string name,
        double lat_deg,
        double lon_deg,
        double mast_height_m = 2.5,
        std::string description = "User-defined custom lunar south pole exploration site."
    ) const;

    // Import/Export horizon profile CSV (azimuth_deg,elevation_deg,obstacle_distance_km)
    [[nodiscard]] static std::expected<HorizonMask, std::string> load_horizon_csv(std::string_view filepath);
    [[nodiscard]] static std::expected<void, std::string> save_horizon_csv(
        const LandingSite& site,
        std::string_view filepath
    );

    [[nodiscard]] const std::vector<NamedFeature>& features() const noexcept { return features_; }

private:
    struct CraterModel {
        const char* name;
        double lat_deg;
        double lon_deg;
        double x_km;
        double y_km;
        double radius_km;
        double depth_m;
        double rim_height_m;
        double flat_floor_frac;
    };

    struct MassifModel {
        const char* name;
        double lat_deg;
        double lon_deg;
        double x_km;
        double y_km;
        double sigma_major_km;
        double sigma_minor_km;
        double orientation_deg;
        double height_m;
    };

    bool using_real_lola_ = false;
    std::string data_source_label_ = "Parametric LOLA Approximation";

    // NASA PDS LRO LOLA LDEM_75S_240M.IMG binary grid (3812 x 3812 int16, 0.5 m scale, 240 m/pixel)
    static constexpr int kLolaLines = 3812;
    static constexpr int kLolaSamples = 3812;
    static constexpr double kLolaScaleKm = 0.240;
    static constexpr double kLolaCenterOffset = 1905.5;
    static constexpr double kLolaHeightFactorM = 0.5;
    std::vector<std::int16_t> lola_pds_grid_;

    std::vector<CraterModel> craters_;
    std::vector<MassifModel> massifs_;
    std::vector<NamedFeature> features_;
    std::vector<LandingSite> sites_;

    // Fallback 512x512 lookup grid if binary PDS file is not present
    static constexpr int kGridSize = 512;
    static constexpr double kHalfExtentKm = 160.0;
    std::vector<float> elevation_grid_;

    bool try_load_pds_lola_img();
    [[nodiscard]] double sample_pds_lola_m(double x_km, double y_km) const noexcept;
    [[nodiscard]] double evaluate_procedural_lola_m(double x_km, double y_km) const noexcept;
};

} // namespace lunar::terrain
