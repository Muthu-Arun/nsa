#include "terrain/south_pole_dem.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <format>
#include <numbers>
#include <sstream>

namespace lunar::terrain {

namespace {

constexpr double wrap_deg_360(double deg) noexcept {
    double r = std::fmod(deg, 360.0);
    if (r < 0.0) {
        r += 360.0;
    }
    return r;
}

double regolith_roughness_m(double x_km, double y_km) noexcept {
    const double n1 = std::sin(0.19 * x_km + 0.13 * y_km) * std::cos(0.17 * x_km - 0.21 * y_km);
    const double n2 = std::sin(0.53 * x_km - 0.41 * y_km + 1.2) * std::cos(0.47 * x_km + 0.39 * y_km);
    const double n3 = std::sin(1.31 * x_km + 1.17 * y_km - 0.7) * std::sin(1.09 * x_km - 1.23 * y_km);
    return 115.0 * n1 + 48.0 * n2 + 16.0 * n3;
}

} // namespace

double HorizonMask::elevation_at_azimuth(double az_deg) const noexcept {
    const double wrapped = wrap_deg_360(az_deg);
    const double f_idx = wrapped / kHorizonStepDeg;
    const int idx0 = static_cast<int>(std::floor(f_idx)) % kHorizonBins;
    const int idx1 = (idx0 + 1) % kHorizonBins;
    const double t = f_idx - std::floor(f_idx);
    return samples[idx0].elevation_deg * (1.0 - t) + samples[idx1].elevation_deg * t;
}

double HorizonMask::distance_at_azimuth(double az_deg) const noexcept {
    const double wrapped = wrap_deg_360(az_deg);
    const double f_idx = wrapped / kHorizonStepDeg;
    const int idx0 = static_cast<int>(std::floor(f_idx)) % kHorizonBins;
    const int idx1 = (idx0 + 1) % kHorizonBins;
    const double t = f_idx - std::floor(f_idx);
    return samples[idx0].obstacle_distance_km * (1.0 - t) + samples[idx1].obstacle_distance_km * t;
}

double HorizonMask::max_elevation_deg() const noexcept {
    double m = -90.0;
    for (const auto& s : samples) {
        m = std::max(m, s.elevation_deg);
    }
    return m;
}

double HorizonMask::min_elevation_deg() const noexcept {
    double m = 90.0;
    for (const auto& s : samples) {
        m = std::min(m, s.elevation_deg);
    }
    return m;
}

double HorizonMask::mean_elevation_deg() const noexcept {
    double sum = 0.0;
    for (const auto& s : samples) {
        sum += s.elevation_deg;
    }
    return sum / static_cast<double>(samples.size());
}

// Exact NASA PDS Polar Stereographic projection around South Pole (-90 deg)
// R = 2 * R_moon * tan((90 + lat) / 2)
std::pair<double, double> SouthPoleDEM::latlon_to_xy_km(double lat_deg, double lon_deg) noexcept {
    const double half_colat_rad = 0.5 * (90.0 + lat_deg) * astro::kDegToRad;
    const double r_km = 2.0 * astro::kLunarRadiusKm * std::tan(half_colat_rad);
    const double lon_rad = lon_deg * astro::kDegToRad;
    return {r_km * std::cos(lon_rad), r_km * std::sin(lon_rad)};
}

std::pair<double, double> SouthPoleDEM::xy_km_to_latlon(double x_km, double y_km) noexcept {
    const double r_km = std::hypot(x_km, y_km);
    const double colat_deg = 2.0 * std::atan(r_km / (2.0 * astro::kLunarRadiusKm)) * astro::kRadToDeg;
    const double lat_deg = -90.0 + colat_deg;
    const double lon_deg = (r_km < 1e-6) ? 0.0 : (std::atan2(y_km, x_km) * astro::kRadToDeg);
    return {lat_deg, lon_deg};
}

bool SouthPoleDEM::try_load_pds_lola_img() {
    const std::array<const char*, 4> candidate_paths = {{
        "data/LDEM_75S_240M.IMG",
        "../data/LDEM_75S_240M.IMG",
        "/home/arun/dev/nsa/data/LDEM_75S_240M.IMG",
        "./LDEM_75S_240M.IMG"
    }};

    for (const char* path : candidate_paths) {
        if (!std::filesystem::exists(path)) continue;
        std::ifstream in(path, std::ios::binary);
        if (!in.is_open()) continue;

        const std::size_t total_samples = static_cast<std::size_t>(kLolaLines) * static_cast<std::size_t>(kLolaSamples);
        const std::size_t expected_bytes = total_samples * sizeof(std::int16_t);

        in.seekg(0, std::ios::end);
        const auto file_size = static_cast<std::size_t>(in.tellg());
        if (file_size < expected_bytes) continue;

        in.seekg(0, std::ios::beg);
        lola_pds_grid_.resize(total_samples);
        in.read(reinterpret_cast<char*>(lola_pds_grid_.data()), static_cast<std::streamsize>(expected_bytes));
        if (in.good() || in.gcount() == static_cast<std::streamsize>(expected_bytes)) {
            using_real_lola_ = true;
            data_source_label_ = "NASA LRO LOLA PDS GDR: LDEM_75S_240M.IMG (3812x3812 px, 240 m/pix, 75°S-90°S)";
            return true;
        }
    }

    lola_pds_grid_.clear();
    using_real_lola_ = false;
    data_source_label_ = "Parametric LOLA Fallback (data/LDEM_75S_240M.IMG not found)";
    return false;
}

double SouthPoleDEM::sample_pds_lola_m(double x_km, double y_km) const noexcept {
    // PDS Polar Stereographic grid:
    // SAMPLE (col) = 1905.5 + y_km / 0.240
    // LINE   (row) = 1905.5 - x_km / 0.240
    const double samp_f = std::clamp(
        kLolaCenterOffset + (y_km / kLolaScaleKm),
        0.0,
        static_cast<double>(kLolaSamples - 1) - 1e-4
    );
    const double line_f = std::clamp(
        kLolaCenterOffset - (x_km / kLolaScaleKm),
        0.0,
        static_cast<double>(kLolaLines - 1) - 1e-4
    );

    const int s0 = static_cast<int>(std::floor(samp_f));
    const int l0 = static_cast<int>(std::floor(line_f));
    const int s1 = std::min(s0 + 1, kLolaSamples - 1);
    const int l1 = std::min(l0 + 1, kLolaLines - 1);

    const double ts = samp_f - static_cast<double>(s0);
    const double tl = line_f - static_cast<double>(l0);

    const double h00 = static_cast<double>(lola_pds_grid_[static_cast<std::size_t>(l0 * kLolaSamples + s0)]) * kLolaHeightFactorM;
    const double h10 = static_cast<double>(lola_pds_grid_[static_cast<std::size_t>(l0 * kLolaSamples + s1)]) * kLolaHeightFactorM;
    const double h01 = static_cast<double>(lola_pds_grid_[static_cast<std::size_t>(l1 * kLolaSamples + s0)]) * kLolaHeightFactorM;
    const double h11 = static_cast<double>(lola_pds_grid_[static_cast<std::size_t>(l1 * kLolaSamples + s1)]) * kLolaHeightFactorM;

    const double h0 = h00 * (1.0 - ts) + h10 * ts;
    const double h1 = h01 * (1.0 - ts) + h11 * ts;
    return h0 * (1.0 - tl) + h1 * tl;
}

SouthPoleDEM::SouthPoleDEM() {
    auto add_crater = [this](const char* name, double lat, double lon,
                             double radius_km, double depth_m, double rim_height_m, double flat_frac) {
        auto [x, y] = latlon_to_xy_km(lat, lon);
        craters_.push_back(CraterModel{
            name, lat, lon, x, y, radius_km, depth_m, rim_height_m, flat_frac
        });
        features_.push_back(NamedFeature{
            .name = name,
            .type = "Crater",
            .lat_deg = lat,
            .lon_deg = lon,
            .x_km = x,
            .y_km = y,
            .radius_km = radius_km
        });
    };

    auto add_massif = [this](const char* name, double lat, double lon,
                             double sig_maj_km, double sig_min_km, double orient_deg, double height_m) {
        auto [x, y] = latlon_to_xy_km(lat, lon);
        massifs_.push_back(MassifModel{
            name, lat, lon, x, y, sig_maj_km, sig_min_km, orient_deg, height_m
        });
        features_.push_back(NamedFeature{
            .name = name,
            .type = "Massif",
            .lat_deg = lat,
            .lon_deg = lon,
            .x_km = x,
            .y_km = y,
            .radius_km = sig_maj_km
        });
    };

    // Real IAU/LOLA South Pole Craters & Massifs for 3D map annotations (and procedural fallback)
    add_crater("Shackleton",  -89.67,  129.8, 10.5, 4150.0, 1850.0, 0.36);
    add_crater("de Gerlache", -88.48,  -87.1, 16.2, 3600.0, 1750.0, 0.42);
    add_crater("Shoemaker",   -88.10,   44.9, 25.9, 3850.0, 1550.0, 0.48);
    add_crater("Faustini",    -87.30,   77.0, 21.2, 3450.0, 1450.0, 0.45);
    add_crater("Haworth",     -86.90,   -4.0, 25.7, 3700.0, 1650.0, 0.46);
    add_crater("Sverdrup",    -88.50, -152.0, 16.4, 3300.0, 1400.0, 0.42);
    add_crater("Slater",      -88.10,  111.3, 12.5, 2950.0, 1350.0, 0.38);
    add_crater("Nobile",      -85.20,   53.5, 36.5, 3550.0, 1800.0, 0.50);
    add_crater("Cabaeus",     -84.90,  -35.5, 49.0, 4000.0, 1600.0, 0.52);
    add_crater("Amundsen",    -84.50,   82.8, 51.5, 4100.0, 1750.0, 0.52);
    add_crater("Wiechert J",  -85.60, -177.0, 17.0, 2900.0, 1200.0, 0.40);
    add_crater("Henson",      -88.55, -128.0, 21.5, 3400.0, 1450.0, 0.44);

    add_massif("Connecting Ridge",        -89.44, -137.6,  9.5,  3.5,  42.0, 3550.0);
    add_massif("Malapert Massif",         -85.99,    2.1, 22.0, 10.5,  88.0, 5050.0);
    add_massif("Mons Mouton (Leibnitz B)",-84.80,   33.8, 26.0, 18.0, 115.0, 5200.0);
    add_massif("Peak Near Shackleton",    -88.81,  123.5, 11.0,  6.5,  30.0, 2950.0);
    add_massif("de Gerlache Massif",      -88.67,  -68.2, 10.5,  5.5, -25.0, 2550.0);
    add_massif("Haworth West Ridge",      -86.89,  -18.5, 15.0,  7.0,  65.0, 2850.0);
    add_massif("Nobile West Ridge",       -85.23,   36.6, 14.0,  7.5,  20.0, 3450.0);

    // Attempt to load real NASA PDS LRO LOLA LDEM_75S_240M.IMG binary grid first
    if (!try_load_pds_lola_img()) {
        // Fallback only if binary file was removed
        elevation_grid_.resize(static_cast<std::size_t>(kGridSize * kGridSize));
        for (int iy = 0; iy < kGridSize; ++iy) {
            const double v = static_cast<double>(iy) / static_cast<double>(kGridSize - 1);
            const double y_km = -kHalfExtentKm + v * (2.0 * kHalfExtentKm);
            for (int ix = 0; ix < kGridSize; ++ix) {
                const double u = static_cast<double>(ix) / static_cast<double>(kGridSize - 1);
                const double x_km = -kHalfExtentKm + u * (2.0 * kHalfExtentKm);
                elevation_grid_[static_cast<std::size_t>(iy * kGridSize + ix)] =
                    static_cast<float>(evaluate_procedural_lola_m(x_km, y_km));
            }
        }
    }

    // Populate curated Artemis III candidate regions & reference sites at their exact LOLA coordinates
    struct SiteSeed {
        const char* id;
        const char* name;
        const char* category;
        double lat_deg;
        double lon_deg;
        double mast_m;
        const char* desc;
        const char* science;
        const char* eng;
    };

    const std::array<SiteSeed, 9> seeds = {{
        {
            "connecting_ridge",
            "Connecting Ridge (Shackleton-de Gerlache)",
            "Artemis III Candidate",
            -89.444, -137.56, 2.5,
            "High narrow ridge connecting Shackleton and de Gerlache rims; one of the highest-illumination 'Peaks of Eternal Light' on the Moon.",
            "Direct walking/rover access to both Shackleton and de Gerlache Permanently Shadowed Regions (PSRs) for volatile ice sampling.",
            "Exceptional solar power (>85% illumination in summer), moderate nearside terrain horizon allows strong Direct-to-Earth windows."
        },
        {
            "shackleton_rim",
            "Shackleton Crater Rim (Poleward Crest)",
            "Artemis III Candidate",
            -89.779, -156.56, 2.5,
            "Elevated rim crest of Shackleton Crater adjacent to the Lunar South Pole.",
            "Immediate rim overlook of Shackleton's 4.2 km deep cold-trap interior containing water-ice deposits.",
            "Commands one of the longest quasi-continuous solar illumination periods anywhere on the lunar surface."
        },
        {
            "de_gerlache_rim_1",
            "de Gerlache Rim 1 (Massif Crest)",
            "Artemis III Candidate",
            -88.668, -68.19, 2.5,
            "Prominent massif crest overlooking the northeast rim of de Gerlache Crater.",
            "High-priority lunar highland crust and adjacent volatile cold traps in de Gerlache crater.",
            "High local elevation (+1.8 km) clears surrounding crater rims for both solar arrays and DTE high-gain antennas."
        },
        {
            "malapert_massif",
            "Malapert Massif Summit",
            "Artemis III Candidate",
            -85.986, 2.10, 2.5,
            "Towering 5.2 km mountain along the South Pole-Aitken basin rim near 0 deg longitude facing Earth.",
            "Ancient lunar highland massif ejecta and South Pole-Aitken basin impact melt stratigraphy.",
            "Premier Direct-to-Earth (DTE) communication relay and landing site with commanding line-of-sight over nearside terrain."
        },
        {
            "mons_mouton",
            "Mons Mouton (Leibnitz Beta Plateau)",
            "Artemis III Candidate",
            -84.801, 33.80, 2.5,
            "Broad, flat-topped 5.8 km high mountain plateau near Nobile and Amundsen craters.",
            "Over 60 km wide benign plateau surface near dark craters; historical VIPER/Artemis target region.",
            "Highest plateau at the South Pole; minimal horizon obstruction yields superb solar and DTE availability."
        },
        {
            "peak_near_shackleton",
            "Peak Near Shackleton",
            "Artemis III Candidate",
            -88.808, 123.54, 2.5,
            "Isolated massif on the farside-east sector near Shackleton and Slater craters.",
            "Samples ancient pre-Nectarian South Pole-Aitken rim material with nearby cold traps.",
            "Strong solar power generation, while central polar ridges partially mask low-elevation Earth libration states."
        },
        {
            "haworth_rim",
            "Haworth Crater Rim Crest",
            "Artemis III Candidate",
            -86.889, -18.48, 2.5,
            "Elevated rim crest along Haworth Crater southwest of Malapert Massif.",
            "Access to Haworth Crater's ancient ultra-cold PSRs (< 40 K) capable of trapping CO2, NH3, and H2O.",
            "Experiences partial northern horizon masking from Malapert Massif, requiring scheduled DTE comm windows."
        },
        {
            "nobile_rim_1",
            "Nobile Rim 1 (West Highland Crest)",
            "Artemis III Candidate",
            -85.228, 36.62, 2.5,
            "Towering 6.8 km highland massif along the western rim of Nobile Crater.",
            "Shallow subsurface water-ice stability zones accessible to short-duration EVA or rover drills.",
            "Commanding +6.8 km elevation provides outstanding Direct-to-Earth and solar horizon clearance."
        },
        {
            "shackleton_floor_psr",
            "Shackleton Interior Floor (PSR Reference)",
            "PSR Reference",
            -89.629, 118.94, 2.5,
            "Deep interior floor (-2.86 km) inside Shackleton Crater — Permanently Shadowed Region (PSR) comparison site.",
            "Direct in-situ water ice and volatile cold trap (~40-50 K surface temperature).",
            "100% permanently shadowed by steep crater walls: 0% solar power and 0% Direct-to-Earth comm (requires rim relay & battery/RTG)."
        }
    }};

    sites_.reserve(seeds.size());
    for (const auto& s : seeds) {
        auto [base_x_km, base_y_km] = latlon_to_xy_km(s.lat_deg, s.lon_deg);
        double best_x_km = base_x_km;
        double best_y_km = base_y_km;
        double ground_alt_m = sample_elevation_m(base_x_km, base_y_km);

        // Snap rim/massif candidate sites to the local topographic crest within a 1.5 km landing ellipse
        if (std::string_view(s.category) != "PSR Reference") {
            for (double dy = -1.5; dy <= 1.5; dy += 0.24) {
                for (double dx = -1.5; dx <= 1.5; dx += 0.24) {
                    if (dx * dx + dy * dy > 2.25) continue;
                    const double h = sample_elevation_m(base_x_km + dx, base_y_km + dy);
                    if (h > ground_alt_m) {
                        ground_alt_m = h;
                        best_x_km = base_x_km + dx;
                        best_y_km = base_y_km + dy;
                    }
                }
            }
        }

        const auto [snapped_lat, snapped_lon] = xy_km_to_latlon(best_x_km, best_y_km);
        astro::SelenographicCoord coord{
            .lat_deg = snapped_lat,
            .lon_deg = snapped_lon,
            .alt_m = ground_alt_m
        };
        sites_.push_back(LandingSite{
            .id = s.id,
            .name = s.name,
            .region_category = s.category,
            .description = s.desc,
            .science_value = s.science,
            .engineering_notes = s.eng,
            .coord = coord,
            .mast_height_m = s.mast_m,
            .horizon = compute_horizon_mask(coord, s.mast_m)
        });
    }
}

double SouthPoleDEM::evaluate_procedural_lola_m(double x_km, double y_km) const noexcept {
    double elev_m = -250.0 + 180.0 * std::tanh(x_km / 65.0) + regolith_roughness_m(x_km, y_km);

    for (const auto& c : craters_) {
        const double d_km = std::hypot(x_km - c.x_km, y_km - c.y_km);
        const double u = d_km / c.radius_km;
        if (u < 2.4) {
            if (u <= 1.0) {
                double wall_t = 0.0;
                if (u > c.flat_floor_frac) {
                    const double s = (u - c.flat_floor_frac) / (1.0 - c.flat_floor_frac);
                    wall_t = s * s * (3.0 - 2.0 * s);
                }
                const double interior_m = -c.depth_m * (1.0 - wall_t) + c.rim_height_m * wall_t;
                elev_m += interior_m;
            } else {
                const double decay = std::exp(-2.6 * (u - 1.0));
                elev_m += c.rim_height_m * decay;
            }
        }
    }

    for (const auto& m : massifs_) {
        const double dx = x_km - m.x_km;
        const double dy = y_km - m.y_km;
        const double ang = m.orientation_deg * astro::kDegToRad;
        const double ca = std::cos(ang);
        const double sa = std::sin(ang);
        const double rx =  dx * ca + dy * sa;
        const double ry = -dx * sa + dy * ca;
        const double q = (rx * rx) / (2.0 * m.sigma_major_km * m.sigma_major_km)
                       + (ry * ry) / (2.0 * m.sigma_minor_km * m.sigma_minor_km);
        if (q < 8.0) {
            elev_m += m.height_m * std::exp(-q);
        }
    }

    return std::clamp(elev_m, -5200.0, 6800.0);
}

double SouthPoleDEM::sample_elevation_m(double x_km, double y_km) const noexcept {
    if (using_real_lola_) {
        return sample_pds_lola_m(x_km, y_km);
    }

    if (x_km <= -kHalfExtentKm || x_km >= kHalfExtentKm ||
        y_km <= -kHalfExtentKm || y_km >= kHalfExtentKm) {
        return evaluate_procedural_lola_m(x_km, y_km);
    }
    const double u = (x_km + kHalfExtentKm) / (2.0 * kHalfExtentKm) * static_cast<double>(kGridSize - 1);
    const double v = (y_km + kHalfExtentKm) / (2.0 * kHalfExtentKm) * static_cast<double>(kGridSize - 1);
    const int ix0 = std::clamp(static_cast<int>(std::floor(u)), 0, kGridSize - 2);
    const int iy0 = std::clamp(static_cast<int>(std::floor(v)), 0, kGridSize - 2);
    const double tx = u - static_cast<double>(ix0);
    const double ty = v - static_cast<double>(iy0);

    const float h00 = elevation_grid_[static_cast<std::size_t>(iy0 * kGridSize + ix0)];
    const float h10 = elevation_grid_[static_cast<std::size_t>(iy0 * kGridSize + ix0 + 1)];
    const float h01 = elevation_grid_[static_cast<std::size_t>((iy0 + 1) * kGridSize + ix0)];
    const float h11 = elevation_grid_[static_cast<std::size_t>((iy0 + 1) * kGridSize + ix0 + 1)];

    const double h0 = h00 * (1.0 - tx) + h10 * tx;
    const double h1 = h01 * (1.0 - tx) + h11 * tx;
    return h0 * (1.0 - ty) + h1 * ty;
}

std::array<float, 3> SouthPoleDEM::sample_normal(double x_km, double y_km) const noexcept {
    constexpr double eps_km = 0.25;
    const double hL = sample_elevation_m(x_km - eps_km, y_km) * 1e-3;
    const double hR = sample_elevation_m(x_km + eps_km, y_km) * 1e-3;
    const double hD = sample_elevation_m(x_km, y_km - eps_km) * 1e-3;
    const double hU = sample_elevation_m(x_km, y_km + eps_km) * 1e-3;

    const double dzdx = (hR - hL) / (2.0 * eps_km);
    const double dzdy = (hU - hD) / (2.0 * eps_km);

    double nx = -dzdx;
    double ny = -dzdy;
    double nz = 1.0;
    const double len = std::sqrt(nx * nx + ny * ny + nz * nz);
    return {
        static_cast<float>(nx / len),
        static_cast<float>(ny / len),
        static_cast<float>(nz / len)
    };
}

HorizonMask SouthPoleDEM::compute_horizon_mask(
    const astro::SelenographicCoord& coord,
    double observer_height_m
) const noexcept {
    HorizonMask mask{};
    const auto [site_x_km, site_y_km] = latlon_to_xy_km(coord.lat_deg, coord.lon_deg);
    const double site_ground_m = sample_elevation_m(site_x_km, site_y_km);
    const double obs_alt_km = (site_ground_m + observer_height_m) * 1e-3;
    const double r0_km = astro::kLunarRadiusKm + obs_alt_km;

    for (int i = 0; i < kHorizonBins; ++i) {
        const double az_deg = static_cast<double>(i) * kHorizonStepDeg;
        const double az_rad = az_deg * astro::kDegToRad;
        const double dir_x = std::cos(az_rad);
        const double dir_y = std::sin(az_rad);

        double max_el_deg = -2.5;
        double best_dist_km = 15.0;

        double d_km = 0.24;
        while (d_km <= 220.0) {
            const double tx_km = site_x_km + d_km * dir_x;
            const double ty_km = site_y_km + d_km * dir_y;
            const double target_elev_km = sample_elevation_m(tx_km, ty_km) * 1e-3;
            const double r1_km = astro::kLunarRadiusKm + target_elev_km;

            const double psi_rad = d_km / astro::kLunarRadiusKm;
            const double cos_psi = std::cos(psi_rad);
            const double sin_psi = std::sin(psi_rad);

            const double dz_local = r1_km * cos_psi - r0_km;
            const double dh_local = r1_km * sin_psi;
            const double el_deg = std::atan2(dz_local, dh_local) * astro::kRadToDeg;

            if (el_deg > max_el_deg) {
                max_el_deg = el_deg;
                best_dist_km = d_km;
            }

            d_km += (d_km < 15.0) ? 0.24 : ((d_km < 60.0) ? 0.48 : 0.96);
        }

        mask.samples[static_cast<std::size_t>(i)] = HorizonSample{
            .azimuth_deg = az_deg,
            .elevation_deg = max_el_deg,
            .obstacle_distance_km = best_dist_km
        };
    }

    return mask;
}

double SouthPoleDEM::compute_horizon_at_azimuth(
    double site_x_km,
    double site_y_km,
    double observer_height_m,
    double az_deg
) const noexcept {
    const double site_ground_m = sample_elevation_m(site_x_km, site_y_km);
    const double r0_km = astro::kLunarRadiusKm + (site_ground_m + observer_height_m) * 1e-3;

    const double az_rad = az_deg * astro::kDegToRad;
    const double dir_x = std::cos(az_rad);
    const double dir_y = std::sin(az_rad);

    double max_el_deg = -2.5;
    double d_km = 0.24;
    while (d_km <= 200.0) {
        const double tx_km = site_x_km + d_km * dir_x;
        const double ty_km = site_y_km + d_km * dir_y;
        const double r1_km = astro::kLunarRadiusKm + sample_elevation_m(tx_km, ty_km) * 1e-3;

        const double psi_rad = d_km / astro::kLunarRadiusKm;
        const double dz_local = r1_km * std::cos(psi_rad) - r0_km;
        const double dh_local = r1_km * std::sin(psi_rad);
        const double el_deg = std::atan2(dz_local, dh_local) * astro::kRadToDeg;

        if (el_deg > max_el_deg) {
            max_el_deg = el_deg;
        }
        d_km += (d_km < 15.0) ? 0.24 : ((d_km < 60.0) ? 0.60 : 1.20);
    }
    return max_el_deg;
}

bool SouthPoleDEM::has_surface_line_of_sight(
    double x0_km,
    double y0_km,
    double mast0_m,
    double x1_km,
    double y1_km,
    double mast1_m
) const noexcept {
    const double total_d_km = std::hypot(x1_km - x0_km, y1_km - y0_km);
    if (total_d_km < 0.25) return true;

    const double z0_km = (sample_elevation_m(x0_km, y0_km) + mast0_m) * 1e-3;
    const double z1_km = (sample_elevation_m(x1_km, y1_km) + mast1_m) * 1e-3;

    const int steps = std::clamp(static_cast<int>(total_d_km / 0.20), 4, 250);
    for (int i = 1; i < steps; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(steps);
        const double sx = x0_km + t * (x1_km - x0_km);
        const double sy = y0_km + t * (y1_km - y0_km);
        const double d_from_0 = t * total_d_km;
        const double d_from_1 = (1.0 - t) * total_d_km;

        // Chord drop due to lunar curvature at intermediate point: d0 * d1 / (2 * R_moon)
        const double curvature_bulge_km = (d_from_0 * d_from_1) / (2.0 * astro::kLunarRadiusKm);
        const double ray_z_km = z0_km * (1.0 - t) + z1_km * t - curvature_bulge_km;
        const double terrain_z_km = sample_elevation_m(sx, sy) * 1e-3;
        if (terrain_z_km > ray_z_km + 0.0005) {
            return false;
        }
    }
    return true;
}

LandingSite SouthPoleDEM::create_site_at_latlon(
    std::string name,
    double lat_deg,
    double lon_deg,
    double mast_height_m,
    std::string description
) const {
    const double clamped_lat = std::clamp(lat_deg, -90.0, -76.0);
    const auto [x_km, y_km] = latlon_to_xy_km(clamped_lat, lon_deg);
    const double ground_alt_m = sample_elevation_m(x_km, y_km);
    astro::SelenographicCoord coord{
        .lat_deg = clamped_lat,
        .lon_deg = lon_deg,
        .alt_m = ground_alt_m
    };

    return LandingSite{
        .id = std::format("custom_{:.2f}_{:.2f}", clamped_lat, lon_deg),
        .name = std::move(name),
        .region_category = "Custom Explorer Site",
        .description = std::move(description),
        .science_value = "User-selected surface coordinate on the NASA LRO LOLA South Pole DEM.",
        .engineering_notes = std::format(
            "Raycasted 360 deg LOLA horizon at ({:.3f} deg, {:.3f} deg), Ground Elevation: {:.0f} m, Mast: {:.1f} m.",
            clamped_lat, lon_deg, ground_alt_m, mast_height_m
        ),
        .coord = coord,
        .mast_height_m = mast_height_m,
        .horizon = compute_horizon_mask(coord, mast_height_m)
    };
}

std::expected<HorizonMask, std::string> SouthPoleDEM::load_horizon_csv(std::string_view filepath) {
    std::ifstream in{std::string(filepath)};
    if (!in.is_open()) {
        return std::unexpected(std::format("Could not open CSV file: {}", filepath));
    }

    struct RawPoint {
        double az;
        double el;
        double dist;
    };
    std::vector<RawPoint> pts;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        double az = 0.0, el = 0.0, dist = 15.0;
        int n = std::sscanf(line.c_str(), "%lf,%lf,%lf", &az, &el, &dist);
        if (n >= 2) {
            pts.push_back({wrap_deg_360(az), std::clamp(el, -45.0, 85.0), std::max(0.1, dist)});
        }
    }

    if (pts.size() < 4) {
        return std::unexpected("CSV must contain at least 4 rows of 'azimuth_deg,elevation_deg[,distance_km]'");
    }

    std::ranges::sort(pts, [](const RawPoint& a, const RawPoint& b) { return a.az < b.az; });

    HorizonMask mask{};
    for (int i = 0; i < kHorizonBins; ++i) {
        const double az = static_cast<double>(i) * kHorizonStepDeg;
        auto it = std::ranges::lower_bound(pts, az, {}, &RawPoint::az);
        const RawPoint& p1 = (it == pts.end()) ? pts.front() : *it;
        const RawPoint& p0 = (it == pts.begin()) ? pts.back() : *std::prev(it);

        double span = p1.az - p0.az;
        if (span <= 0.0) span += 360.0;
        double offset = az - p0.az;
        if (offset < 0.0) offset += 360.0;
        const double t = (span > 1e-6) ? std::clamp(offset / span, 0.0, 1.0) : 0.0;

        mask.samples[static_cast<std::size_t>(i)] = HorizonSample{
            .azimuth_deg = az,
            .elevation_deg = p0.el * (1.0 - t) + p1.el * t,
            .obstacle_distance_km = p0.dist * (1.0 - t) + p1.dist * t
        };
    }

    return mask;
}

std::expected<void, std::string> SouthPoleDEM::save_horizon_csv(
    const LandingSite& site,
    std::string_view filepath
) {
    std::ofstream out{std::string(filepath)};
    if (!out.is_open()) {
        return std::unexpected(std::format("Failed to open '{}' for writing", filepath));
    }

    out << std::format("# Lunar South Pole 360-Degree Horizon Mask (NASA LRO LOLA LDEM_75S_240M)\n");
    out << std::format("# Site: {} ({:.4f} deg Lat, {:.4f} deg Lon, {:.1f} m Alt, {:.1f} m Mast)\n",
                       site.name, site.coord.lat_deg, site.coord.lon_deg, site.coord.alt_m, site.mast_height_m);
    out << "azimuth_deg,elevation_deg,obstacle_distance_km\n";
    for (const auto& s : site.horizon.samples) {
        out << std::format("{:.2f},{:.4f},{:.3f}\n",
                           s.azimuth_deg, s.elevation_deg, s.obstacle_distance_km);
    }
    return {};
}

} // namespace lunar::terrain
