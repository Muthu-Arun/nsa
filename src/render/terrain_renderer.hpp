#pragma once

#include "astro/ephemeris.hpp"
#include "terrain/south_pole_dem.hpp"

#include <array>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace lunar::render {

enum class TerrainColorMode : int {
    RealisticRegolith = 0,
    HypsometricLOLA   = 1,
    IlluminationMask  = 2,
    SlopeHazardMap    = 3
};

struct Camera3D {
    float yaw_deg = -42.0f;
    float pitch_deg = 38.0f;
    float distance_km = 245.0f;
    float target_x_km = 0.0f;
    float target_y_km = 0.0f;
    float target_z_km = 0.0f;
    float vertical_exaggeration = 3.2f;
};

struct ProjectedPoint {
    float screen_x = 0.0f;
    float screen_y = 0.0f;
    float depth = 0.0f;
    bool visible = false;
};

class TerrainRenderer {
public:
    TerrainRenderer() = default;
    ~TerrainRenderer();

    TerrainRenderer(const TerrainRenderer&) = delete;
    TerrainRenderer& operator=(const TerrainRenderer&) = delete;

    bool initialize(const terrain::SouthPoleDEM& dem);
    void shutdown();

    void render_to_fbo(
        int width,
        int height,
        const Camera3D& cam,
        TerrainColorMode color_mode,
        bool enable_raymarched_shadows,
        bool show_latlon_grid,
        const astro::HorizonCoord& sun_pole_hz,
        const astro::HorizonCoord& earth_pole_hz,
        float active_site_x_km,
        float active_site_y_km,
        float active_site_z_km
    );

    [[nodiscard]] unsigned int fbo_texture() const noexcept { return color_tex_; }

    // Project a 3D world point (x_km, y_km, z_km_unexaggerated) to 2D viewport pixel coordinates
    [[nodiscard]] ProjectedPoint project_to_screen(
        double x_km,
        double y_km,
        double z_km,
        int viewport_w,
        int viewport_h
    ) const noexcept;

    // Unproject a 2D viewport mouse click (mx, my) onto the DEM surface -> returns (x_km, y_km)
    [[nodiscard]] std::optional<std::pair<double, double>> pick_surface_xy_km(
        float mouse_x,
        float mouse_y,
        int viewport_w,
        int viewport_h,
        const terrain::SouthPoleDEM& dem,
        const Camera3D& cam
    ) const noexcept;

    // Export current 3D FBO texture or full OpenGL window framebuffer to a standard .png file
    [[nodiscard]] std::expected<void, std::string> save_fbo_png(std::string_view filepath) const;
    [[nodiscard]] static std::expected<void, std::string> save_window_png(
        int width,
        int height,
        std::string_view filepath
    );

    // Headless CPU raycaster & chart exporter for generating high-res LOLA South Pole PNGs without X11
    [[nodiscard]] static bool export_headless_deck_pngs(
        const terrain::SouthPoleDEM& dem,
        double jd
    );

private:
    bool initialized_ = false;
    int fbo_width_ = 0;
    int fbo_height_ = 0;

    unsigned int fbo_ = 0;
    unsigned int color_tex_ = 0;
    unsigned int depth_rbo_ = 0;

    unsigned int terrain_prog_ = 0;
    unsigned int line_prog_ = 0;

    unsigned int terrain_vao_ = 0;
    unsigned int terrain_vbo_ = 0;
    unsigned int terrain_ebo_ = 0;
    int index_count_ = 0;

    unsigned int line_vao_ = 0;
    unsigned int line_vbo_ = 0;

    unsigned int heightmap_tex_ = 0;

    std::array<float, 16> last_view_proj_{};
    float last_vert_exag_ = 3.2f;

    void ensure_fbo_size(int width, int height);
};

} // namespace lunar::render
