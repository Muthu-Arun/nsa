#define GL_GLEXT_PROTOTYPES
#include "render/terrain_renderer.hpp"

#include <GL/gl.h>
#include <GL/glext.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <vector>

namespace lunar::render {

namespace {

using Mat4 = std::array<float, 16>; // Column-major 4x4 matrix

Mat4 mat4_identity() noexcept {
    return {
        1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1
    };
}

Mat4 mat4_mul(const Mat4& a, const Mat4& b) noexcept {
    Mat4 r{};
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) {
                sum += a[k * 4 + row] * b[col * 4 + k];
            }
            r[col * 4 + row] = sum;
        }
    }
    return r;
}

Mat4 mat4_perspective(float fov_y_deg, float aspect, float z_near, float z_far) noexcept {
    const float f = 1.0f / std::tan(fov_y_deg * 0.5f * static_cast<float>(astro::kDegToRad));
    Mat4 m{};
    m[0] = f / std::max(0.01f, aspect);
    m[5] = f;
    m[10] = (z_far + z_near) / (z_near - z_far);
    m[11] = -1.0f;
    m[14] = (2.0f * z_far * z_near) / (z_near - z_far);
    return m;
}

Mat4 mat4_look_at(
    float ex, float ey, float ez,
    float cx, float cy, float cz,
    float ux, float uy, float uz
) noexcept {
    float fx = cx - ex;
    float fy = cy - ey;
    float fz = cz - ez;
    const float flen = std::max(1e-6f, std::sqrt(fx * fx + fy * fy + fz * fz));
    fx /= flen; fy /= flen; fz /= flen;

    // s = f x u
    float sx = fy * uz - fz * uy;
    float sy = fz * ux - fx * uz;
    float sz = fx * uy - fy * ux;
    const float slen = std::max(1e-6f, std::sqrt(sx * sx + sy * sy + sz * sz));
    sx /= slen; sy /= slen; sz /= slen;

    // u' = s x f
    const float upx = sy * fz - sz * fy;
    const float upy = sz * fx - sx * fz;
    const float upz = sx * fy - sy * fx;

    Mat4 m = mat4_identity();
    m[0] = sx;  m[4] = sy;  m[8]  = sz;  m[12] = -(sx * ex + sy * ey + sz * ez);
    m[1] = upx; m[5] = upy; m[9]  = upz; m[13] = -(upx * ex + upy * ey + upz * ez);
    m[2] = -fx; m[6] = -fy; m[10] = -fz; m[14] =  (fx * ex + fy * ey + fz * ez);
    return m;
}

unsigned int compile_shader(GLenum type, const char* src) {
    unsigned int sh = glCreateShader(type);
    glShaderSource(sh, 1, &src, nullptr);
    glCompileShader(sh);
    int ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(sh, sizeof(log), nullptr, log);
        std::fprintf(stderr, "OpenGL Shader Compile Error: %s\n", log);
    }
    return sh;
}

unsigned int create_program(const char* vs_src, const char* fs_src) {
    unsigned int vs = compile_shader(GL_VERTEX_SHADER, vs_src);
    unsigned int fs = compile_shader(GL_FRAGMENT_SHADER, fs_src);
    unsigned int prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    return prog;
}

const char* kTerrainVS = R"GLSL(
#version 330 core
layout(location = 0) in vec3 a_PosKm;   // (x_km, y_km, z_km_unexaggerated)
layout(location = 1) in vec3 a_Normal;  // Surface normal

uniform mat4 u_ViewProj;
uniform float u_VertExag;

out vec3 v_WorldKm;
out vec3 v_Normal;

void main() {
    v_WorldKm = a_PosKm;
    v_Normal = normalize(vec3(a_Normal.x * u_VertExag, a_Normal.y * u_VertExag, a_Normal.z));
    vec3 scaledPos = vec3(a_PosKm.x, a_PosKm.y, a_PosKm.z * u_VertExag);
    gl_Position = u_ViewProj * vec4(scaledPos, 1.0);
}
)GLSL";

const char* kTerrainFS = R"GLSL(
#version 330 core
in vec3 v_WorldKm;
in vec3 v_Normal;

uniform sampler2D u_HeightMap;
uniform vec3 u_SunDir;         // Unit vector toward Sun in South Pole Grid (x,y,z)
uniform int u_ColorMode;       // 0=Regolith, 1=Hypsometric, 2=Illumination, 3=Slope
uniform int u_EnableShadows;
uniform int u_ShowGrid;
uniform vec2 u_ActiveSiteXY;

out vec4 FragColor;

// LOLA scientific hypsometric color ramp (-4.5 km to +5.2 km)
vec3 hypsometric_color(float elev_km) {
    float t = clamp((elev_km + 4.2) / 9.2, 0.0, 1.0);
    vec3 c0 = vec3(0.14, 0.08, 0.36); // Deep crater floor (-4 km)
    vec3 c1 = vec3(0.12, 0.38, 0.72); // Lowlands (-2 km)
    vec3 c2 = vec3(0.18, 0.68, 0.52); // Datum (0 km)
    vec3 c3 = vec3(0.86, 0.78, 0.28); // Highlands (+2 km)
    vec3 c4 = vec3(0.92, 0.32, 0.20); // Massif crests (+3.8 km)
    vec3 c5 = vec3(0.98, 0.96, 0.98); // Highest peaks (+5 km)

    if (t < 0.20) return mix(c0, c1, t / 0.20);
    if (t < 0.42) return mix(c1, c2, (t - 0.20) / 0.22);
    if (t < 0.66) return mix(c2, c3, (t - 0.42) / 0.24);
    if (t < 0.86) return mix(c3, c4, (t - 0.66) / 0.20);
    return mix(c4, c5, (t - 0.86) / 0.14);
}

// Raymarch across the 512x512 South Pole heightmap to test real-time lunar shadow
float compute_raymarched_shadow(vec3 pos_km, vec3 sun_dir) {
    vec2 horiz_dir = normalize(sun_dir.xy + vec2(1e-6));
    float tan_sun_el = sun_dir.z / max(1e-4, length(sun_dir.xy));

    // March out to 135 km in 42 adaptive steps
    float d_km = 0.65;
    float min_margin = 10.0;
    const float R_moon = 1737.4;

    for (int i = 0; i < 42; ++i) {
        vec2 sample_xy = pos_km.xy + horiz_dir * d_km;
        if (abs(sample_xy.x) > 159.5 || abs(sample_xy.y) > 159.5) break;

        vec2 uv = (sample_xy + vec2(160.0)) / 320.0;
        float terrain_m = texture(u_HeightMap, uv).r;
        float terrain_km = terrain_m * 0.001;

        // Account for lunar surface curvature drop: d^2 / (2 * R_moon)
        float curvature_drop_km = (d_km * d_km) / (2.0 * R_moon);
        float ray_z_km = pos_km.z + d_km * tan_sun_el + curvature_drop_km;

        float clearance_km = ray_z_km - terrain_km;
        // Angular margin in degrees
        float margin_deg = degrees(atan(clearance_km, d_km));
        min_margin = min(min_margin, margin_deg);
        if (min_margin < -0.28) {
            return 0.0; // Deep umbra
        }
        d_km += (d_km < 12.0) ? 0.9 : 3.2;
    }

    // Smooth penumbra transition across the solar disk angular radius (~0.266 deg)
    return smoothstep(-0.27, 0.27, min_margin);
}

void main() {
    vec3 N = normalize(v_Normal);
    vec3 L = normalize(u_SunDir);

    float shadow = 1.0;
    if (u_EnableShadows != 0) {
        shadow = compute_raymarched_shadow(v_WorldKm, L);
    }

    float ndotl = max(0.0, dot(N, L));
    float slope_deg = degrees(acos(clamp(v_Normal.z, 0.0, 1.0)));

    vec3 base_color = vec3(0.62, 0.63, 0.66);
    if (u_ColorMode == 0) {
        // Realistic Lunar Regolith with subtle albedo variation by elevation
        float alb = clamp(0.48 + 0.06 * v_WorldKm.z, 0.32, 0.78);
        base_color = vec3(alb, alb * 0.99, alb * 0.97);
    } else if (u_ColorMode == 1) {
        base_color = hypsometric_color(v_WorldKm.z);
    } else if (u_ColorMode == 2) {
        // High-contrast Illumination vs PSR shadow mode
        vec3 lit_col = vec3(1.00, 0.84, 0.34);
        vec3 dark_col = vec3(0.09, 0.13, 0.26);
        base_color = mix(dark_col, lit_col, shadow);
    } else {
        // Slope Hazard Map (<5 deg green safe, 5-15 deg amber, >15 deg crimson)
        float s1 = smoothstep(4.0, 10.0, slope_deg);
        float s2 = smoothstep(10.0, 20.0, slope_deg);
        vec3 c_safe = vec3(0.18, 0.78, 0.44);
        vec3 c_warn = vec3(0.94, 0.74, 0.20);
        vec3 c_crit = vec3(0.90, 0.22, 0.26);
        base_color = mix(mix(c_safe, c_warn, s1), c_crit, s2);
    }

    // Lommel-Seeliger + ambient earthshine lighting so shadowed craters remain legible
    float direct_light = shadow * (0.25 + 0.85 * ndotl);
    float ambient = (u_ColorMode == 2) ? 0.32 : 0.19;
    vec3 color = base_color * (ambient + direct_light);

    // Optional polar selenographic grid overlay (every 1 deg latitude = ~30.3 km, and 30 deg lon spokes)
    if (u_ShowGrid != 0) {
        float r_km = length(v_WorldKm.xy);
        float deg_from_pole = degrees(asin(clamp(r_km / 1737.4, 0.0, 1.0)));
        float lat_line = abs(fract(deg_from_pole) - 0.5);
        if (lat_line > 0.482) {
            color = mix(color, vec3(0.38, 0.72, 0.96), 0.32);
        }
        if (r_km > 3.0) {
            float lon_deg = degrees(atan(v_WorldKm.y, v_WorldKm.x));
            float lon_grid = abs(fract(lon_deg / 30.0) - 0.5);
            if (lon_grid > 0.490) {
                color = mix(color, vec3(0.38, 0.72, 0.96), 0.24);
            }
        }
    }

    // Highlight ring around active selected landing site (2.5 km radius pulse ring)
    float d_site = length(v_WorldKm.xy - u_ActiveSiteXY);
    if (abs(d_site - 2.4) < 0.38) {
        color = mix(color, vec3(0.15, 0.96, 1.00), 0.85);
    }

    FragColor = vec4(color, 1.0);
}
)GLSL";

const char* kLineVS = R"GLSL(
#version 330 core
layout(location = 0) in vec3 a_Pos;
layout(location = 1) in vec3 a_Color;

uniform mat4 u_ViewProj;
out vec3 v_Color;

void main() {
    v_Color = a_Color;
    gl_Position = u_ViewProj * vec4(a_Pos, 1.0);
}
)GLSL";

const char* kLineFS = R"GLSL(
#version 330 core
in vec3 v_Color;
out vec4 FragColor;
void main() {
    FragColor = vec4(v_Color, 1.0);
}
)GLSL";

} // namespace

TerrainRenderer::~TerrainRenderer() {
    shutdown();
}

bool TerrainRenderer::initialize(const terrain::SouthPoleDEM& dem) {
    if (initialized_) return true;

    terrain_prog_ = create_program(kTerrainVS, kTerrainFS);
    line_prog_ = create_program(kLineVS, kLineFS);

    // Upload 1024x1024 R32F heightmap texture for high-res real-time fragment raymarched LOLA shadows
    constexpr int tex_res = 1024;
    std::vector<float> hdata(static_cast<std::size_t>(tex_res * tex_res));
    for (int iy = 0; iy < tex_res; ++iy) {
        const double y_km = -160.0 + (320.0 * iy) / static_cast<double>(tex_res - 1);
        for (int ix = 0; ix < tex_res; ++ix) {
            const double x_km = -160.0 + (320.0 * ix) / static_cast<double>(tex_res - 1);
            hdata[static_cast<std::size_t>(iy * tex_res + ix)] =
                static_cast<float>(dem.sample_elevation_m(x_km, y_km));
        }
    }

    glGenTextures(1, &heightmap_tex_);
    glBindTexture(GL_TEXTURE_2D, heightmap_tex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, tex_res, tex_res, 0, GL_RED, GL_FLOAT, hdata.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    // Build 280x280 3D LOLA terrain mesh over [-155 km, +155 km]
    constexpr int N = 280;
    constexpr double half_ext = 155.0;

    struct Vertex {
        float x, y, z;
        float nx, ny, nz;
    };
    std::vector<Vertex> verts(static_cast<std::size_t>(N * N));

    for (int iy = 0; iy < N; ++iy) {
        const double y_km = -half_ext + (2.0 * half_ext * iy) / static_cast<double>(N - 1);
        for (int ix = 0; ix < N; ++ix) {
            const double x_km = -half_ext + (2.0 * half_ext * ix) / static_cast<double>(N - 1);
            const double z_km = dem.sample_elevation_m(x_km, y_km) * 1e-3;
            const auto norm = dem.sample_normal(x_km, y_km);
            verts[static_cast<std::size_t>(iy * N + ix)] = Vertex{
                static_cast<float>(x_km),
                static_cast<float>(y_km),
                static_cast<float>(z_km),
                norm[0], norm[1], norm[2]
            };
        }
    }

    std::vector<unsigned int> indices;
    indices.reserve(static_cast<std::size_t>((N - 1) * (N - 1) * 6));
    for (int iy = 0; iy < N - 1; ++iy) {
        for (int ix = 0; ix < N - 1; ++ix) {
            const unsigned int i00 = static_cast<unsigned int>(iy * N + ix);
            const unsigned int i10 = i00 + 1;
            const unsigned int i01 = static_cast<unsigned int>((iy + 1) * N + ix);
            const unsigned int i11 = i01 + 1;
            indices.push_back(i00);
            indices.push_back(i10);
            indices.push_back(i11);
            indices.push_back(i00);
            indices.push_back(i11);
            indices.push_back(i01);
        }
    }
    index_count_ = static_cast<int>(indices.size());

    glGenVertexArrays(1, &terrain_vao_);
    glGenBuffers(1, &terrain_vbo_);
    glGenBuffers(1, &terrain_ebo_);

    glBindVertexArray(terrain_vao_);
    glBindBuffer(GL_ARRAY_BUFFER, terrain_vbo_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(verts.size() * sizeof(Vertex)), verts.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, terrain_ebo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(indices.size() * sizeof(unsigned int)), indices.data(), GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(3 * sizeof(float)));

    // Dynamic line VAO/VBO for 3D Sun & Earth line-of-sight vectors and compass axes
    glGenVertexArrays(1, &line_vao_);
    glGenBuffers(1, &line_vbo_);
    glBindVertexArray(line_vao_);
    glBindBuffer(GL_ARRAY_BUFFER, line_vbo_);
    glBufferData(GL_ARRAY_BUFFER, 128 * 6 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), reinterpret_cast<void*>(3 * sizeof(float)));

    glBindVertexArray(0);
    initialized_ = true;
    return true;
}

void TerrainRenderer::shutdown() {
    if (!initialized_) return;
    if (fbo_) glDeleteFramebuffers(1, &fbo_);
    if (color_tex_) glDeleteTextures(1, &color_tex_);
    if (depth_rbo_) glDeleteRenderbuffers(1, &depth_rbo_);
    if (heightmap_tex_) glDeleteTextures(1, &heightmap_tex_);
    if (terrain_vao_) glDeleteVertexArrays(1, &terrain_vao_);
    if (terrain_vbo_) glDeleteBuffers(1, &terrain_vbo_);
    if (terrain_ebo_) glDeleteBuffers(1, &terrain_ebo_);
    if (line_vao_) glDeleteVertexArrays(1, &line_vao_);
    if (line_vbo_) glDeleteBuffers(1, &line_vbo_);
    if (terrain_prog_) glDeleteProgram(terrain_prog_);
    if (line_prog_) glDeleteProgram(line_prog_);
    initialized_ = false;
}

void TerrainRenderer::ensure_fbo_size(int width, int height) {
    width = std::clamp(width, 64, 4096);
    height = std::clamp(height, 64, 4096);
    if (fbo_ != 0 && width == fbo_width_ && height == fbo_height_) {
        return;
    }

    fbo_width_ = width;
    fbo_height_ = height;

    if (!fbo_) glGenFramebuffers(1, &fbo_);
    if (!color_tex_) glGenTextures(1, &color_tex_);
    if (!depth_rbo_) glGenRenderbuffers(1, &depth_rbo_);

    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);

    glBindTexture(GL_TEXTURE_2D, color_tex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, fbo_width_, fbo_height_, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color_tex_, 0);

    glBindRenderbuffer(GL_RENDERBUFFER, depth_rbo_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, fbo_width_, fbo_height_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, depth_rbo_);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void TerrainRenderer::render_to_fbo(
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
) {
    if (!initialized_) return;
    ensure_fbo_size(width, height);

    GLint prev_fbo = 0;
    GLint prev_vp[4] = {0, 0, 0, 0};
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prev_fbo);
    glGetIntegerv(GL_VIEWPORT, prev_vp);

    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glViewport(0, 0, fbo_width_, fbo_height_);
    glEnable(GL_DEPTH_TEST);
    glClearColor(0.035f, 0.045f, 0.075f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    const float yaw_rad = cam.yaw_deg * static_cast<float>(astro::kDegToRad);
    const float pitch_rad = std::clamp(cam.pitch_deg, 5.0f, 89.0f) * static_cast<float>(astro::kDegToRad);

    const float eye_x = cam.target_x_km + cam.distance_km * std::cos(pitch_rad) * std::cos(yaw_rad);
    const float eye_y = cam.target_y_km + cam.distance_km * std::cos(pitch_rad) * std::sin(yaw_rad);
    const float eye_z = cam.target_z_km * cam.vertical_exaggeration + cam.distance_km * std::sin(pitch_rad);

    const float aspect = static_cast<float>(fbo_width_) / static_cast<float>(std::max(1, fbo_height_));
    const Mat4 proj = mat4_perspective(42.0f, aspect, 1.5f, 1200.0f);
    const Mat4 view = mat4_look_at(
        eye_x, eye_y, eye_z,
        cam.target_x_km, cam.target_y_km, cam.target_z_km * cam.vertical_exaggeration,
        0.0f, 0.0f, 1.0f
    );
    last_view_proj_ = mat4_mul(proj, view);
    last_vert_exag_ = cam.vertical_exaggeration;

    // Compute 3D unit vector to Sun in South Pole Grid
    const double sun_az = sun_pole_hz.azimuth_deg * astro::kDegToRad;
    const double sun_el = sun_pole_hz.elevation_deg * astro::kDegToRad;
    const float sun_dx = static_cast<float>(std::cos(sun_el) * std::cos(sun_az));
    const float sun_dy = static_cast<float>(std::cos(sun_el) * std::sin(sun_az));
    const float sun_dz = static_cast<float>(std::sin(sun_el));

    glUseProgram(terrain_prog_);
    glUniformMatrix4fv(glGetUniformLocation(terrain_prog_, "u_ViewProj"), 1, GL_FALSE, last_view_proj_.data());
    glUniform1f(glGetUniformLocation(terrain_prog_, "u_VertExag"), cam.vertical_exaggeration);
    glUniform3f(glGetUniformLocation(terrain_prog_, "u_SunDir"), sun_dx, sun_dy, sun_dz);
    glUniform1i(glGetUniformLocation(terrain_prog_, "u_ColorMode"), static_cast<int>(color_mode));
    glUniform1i(glGetUniformLocation(terrain_prog_, "u_EnableShadows"), enable_raymarched_shadows ? 1 : 0);
    glUniform1i(glGetUniformLocation(terrain_prog_, "u_ShowGrid"), show_latlon_grid ? 1 : 0);
    glUniform2f(glGetUniformLocation(terrain_prog_, "u_ActiveSiteXY"), active_site_x_km, active_site_y_km);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, heightmap_tex_);
    glUniform1i(glGetUniformLocation(terrain_prog_, "u_HeightMap"), 0);

    glBindVertexArray(terrain_vao_);
    glDrawElements(GL_TRIANGLES, index_count_, GL_UNSIGNED_INT, nullptr);

    // Draw 3D Line-of-Sight rays from the active landing site toward Sun (gold) and Earth (cyan)
    const double earth_az = earth_pole_hz.azimuth_deg * astro::kDegToRad;
    const double earth_el = earth_pole_hz.elevation_deg * astro::kDegToRad;
    const float earth_dx = static_cast<float>(std::cos(earth_el) * std::cos(earth_az));
    const float earth_dy = static_cast<float>(std::cos(earth_el) * std::sin(earth_az));
    const float earth_dz = static_cast<float>(std::sin(earth_el));

    const float sx = active_site_x_km;
    const float sy = active_site_y_km;
    const float sz = active_site_z_km * cam.vertical_exaggeration + 0.4f;
    constexpr float ray_len = 95.0f;

    struct LineVert { float x, y, z, r, g, b; };
    const std::array<LineVert, 6> lines = {{
        // Sun Ray (Gold)
        {sx, sy, sz, 1.0f, 0.85f, 0.20f},
        {sx + ray_len * sun_dx, sy + ray_len * sun_dy, sz + ray_len * sun_dz * cam.vertical_exaggeration, 1.0f, 0.92f, 0.35f},
        // Earth Ray (Cyan)
        {sx, sy, sz, 0.15f, 0.85f, 1.0f},
        {sx + ray_len * earth_dx, sy + ray_len * earth_dy, sz + ray_len * earth_dz * cam.vertical_exaggeration, 0.35f, 0.95f, 1.0f},
        // Vertical beacon pin at active site
        {sx, sy, sz - 0.4f, 0.20f, 1.0f, 0.65f},
        {sx, sy, sz + 14.0f, 0.20f, 1.0f, 0.65f}
    }};

    glUseProgram(line_prog_);
    glUniformMatrix4fv(glGetUniformLocation(line_prog_, "u_ViewProj"), 1, GL_FALSE, last_view_proj_.data());
    glBindVertexArray(line_vao_);
    glBindBuffer(GL_ARRAY_BUFFER, line_vbo_);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(lines), lines.data());
    glLineWidth(2.5f);
    glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(lines.size()));
    glLineWidth(1.0f);

    glBindVertexArray(0);
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(prev_fbo));
    glViewport(prev_vp[0], prev_vp[1], prev_vp[2], prev_vp[3]);
}

ProjectedPoint TerrainRenderer::project_to_screen(
    double x_km,
    double y_km,
    double z_km,
    int viewport_w,
    int viewport_h
) const noexcept {
    const float x = static_cast<float>(x_km);
    const float y = static_cast<float>(y_km);
    const float z = static_cast<float>(z_km) * last_vert_exag_;

    const auto& m = last_view_proj_;
    const float cx = m[0] * x + m[4] * y + m[8]  * z + m[12];
    const float cy = m[1] * x + m[5] * y + m[9]  * z + m[13];
    const float cz = m[2] * x + m[6] * y + m[10] * z + m[14];
    const float cw = m[3] * x + m[7] * y + m[11] * z + m[15];

    if (cw <= 0.01f) {
        return ProjectedPoint{0.0f, 0.0f, cw, false};
    }

    const float ndc_x = cx / cw;
    const float ndc_y = cy / cw;
    const float ndc_z = cz / cw;

    const bool vis = (ndc_x >= -1.05f && ndc_x <= 1.05f && ndc_y >= -1.05f && ndc_y <= 1.05f && ndc_z <= 1.0f);
    // Note: FBO texture is displayed with flipped Y in ImGui::Image((uv0=(0,1), uv1=(1,0)))
    const float sx = (ndc_x * 0.5f + 0.5f) * static_cast<float>(viewport_w);
    const float sy = (1.0f - (ndc_y * 0.5f + 0.5f)) * static_cast<float>(viewport_h);

    return ProjectedPoint{sx, sy, cw, vis};
}

std::optional<std::pair<double, double>> TerrainRenderer::pick_surface_xy_km(
    float mouse_x,
    float mouse_y,
    int viewport_w,
    int viewport_h,
    const terrain::SouthPoleDEM& dem,
    const Camera3D& cam
) const noexcept {
    if (viewport_w <= 0 || viewport_h <= 0) return std::nullopt;

    // Sample a coarse then fine grid of surface points to find closest projected point under cursor
    double best_x = 0.0;
    double best_y = 0.0;
    float best_dist_sq = 1e12f;

    for (double y = -150.0; y <= 150.0; y += 4.0) {
        for (double x = -150.0; x <= 150.0; x += 4.0) {
            const double z = dem.sample_elevation_m(x, y) * 1e-3;
            const auto p = project_to_screen(x, y, z, viewport_w, viewport_h);
            if (!p.visible) continue;
            const float dx = p.screen_x - mouse_x;
            const float dy = p.screen_y - mouse_y;
            const float d2 = dx * dx + dy * dy;
            if (d2 < best_dist_sq) {
                best_dist_sq = d2;
                best_x = x;
                best_y = y;
            }
        }
    }

    if (best_dist_sq > 900.0f) { // > 30 px away
        return std::nullopt;
    }

    // Refine around (best_x, best_y)
    const double cx = best_x;
    const double cy = best_y;
    for (double y = cy - 4.0; y <= cy + 4.0; y += 0.4) {
        for (double x = cx - 4.0; x <= cx + 4.0; x += 0.4) {
            const double z = dem.sample_elevation_m(x, y) * 1e-3;
            const auto p = project_to_screen(x, y, z, viewport_w, viewport_h);
            if (!p.visible) continue;
            const float dx = p.screen_x - mouse_x;
            const float dy = p.screen_y - mouse_y;
            const float d2 = dx * dx + dy * dy;
            if (d2 < best_dist_sq) {
                best_dist_sq = d2;
                best_x = x;
                best_y = y;
            }
        }
    }

    (void)cam;
    return std::pair<double, double>{best_x, best_y};
}

} // namespace lunar::render
