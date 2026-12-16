#include "musa-engine/backend/render/shaders/shader_source.hpp"

namespace musa::render {

const char* vertex_prefix() {
    return R"glsl(
#ifdef GL_ES
precision highp float;
#endif
attribute vec3 a_position;
attribute vec4 a_normal;
attribute vec2 a_uv;
attribute vec4 a_color;
uniform mat4 u_viewproj;
uniform mat4 u_model;
uniform float u_time;
uniform vec3 u_wind;
uniform vec3 u_camera;
vec3 musa_sway(vec3 world, float weight) {
    float h = max(a_position.y, 0.0) * u_model[1].y;
    float gust = 0.55 + 0.45 * sin(u_time * 2.1 + world.x * 0.31 + world.z * 0.23);
    return u_wind * (gust * h * weight * 0.008);
}
uniform vec4 u_terrain;
uniform float u_terrain_c;
float musa_height(vec2 p) {
    float k = u_terrain.y;
    return u_terrain.x * (0.6 * sin(p.x * k + u_terrain.z) * sin(p.y * k * 0.8 + u_terrain.w) + 0.4 * sin((p.x + p.y) * k * 0.45 + u_terrain_c));
}
)glsl";
}

const char* fragment_prefix() {
    return R"glsl(
#ifdef GL_ES
precision mediump float;
#endif
uniform sampler2D u_texture;
uniform vec4 u_tint;
uniform vec3 u_light_dir;
uniform vec3 u_light_color;
uniform vec3 u_ambient;
uniform vec3 u_fog_color;
uniform vec2 u_fog_range;
vec4 musa_lit(vec4 base, vec3 normal) {
    float diffuse = abs(dot(normalize(normal), u_light_dir));
    return vec4(base.rgb * (u_ambient + u_light_color * diffuse), base.a);
}
vec3 musa_fog(vec3 color, float depth) {
    return mix(color, u_fog_color, clamp((depth - u_fog_range.x) / (u_fog_range.y - u_fog_range.x), 0.0, 1.0));
}
)glsl";
}

const char* lighting_prefix() {
    return R"glsl(
uniform vec4 u_tint;
uniform vec3 u_light_dir;
uniform vec3 u_light_color;
uniform vec3 u_ambient;
uniform vec3 u_ground;
uniform vec3 u_fog_color;
uniform vec2 u_fog_range;
varying vec3 v_add;
#define MUSA_FOG(depth) { float f_ = clamp(((depth) - u_fog_range.x) / (u_fog_range.y - u_fog_range.x), 0.0, 1.0); v_color.rgb *= 1.0 - f_; v_add = u_fog_color * f_; }
vec4 musa_vertex_color(vec4 color, vec3 normal) {
    vec3 n = normalize(normal);
    float diffuse = max(dot(n, u_light_dir) + 0.2, 0.0) * 0.8333;
    vec3 sky = mix(u_ground, u_ambient, n.y * 0.5 + 0.5);
    return vec4(color.rgb * u_tint.rgb * (sky + u_light_color * diffuse), color.a * u_tint.a);
}
vec4 musa_foliage_color(vec4 color, vec3 normal) {
    float diffuse = abs(dot(normalize(normal), u_light_dir));
    return vec4(color.rgb * u_tint.rgb * (u_ambient + u_light_color * diffuse), color.a * u_tint.a);
}
)glsl";
}

const char* fragment_minimal_prefix() {
    return R"glsl(
#ifdef GL_ES
precision mediump float;
#endif
uniform sampler2D u_texture;
varying vec3 v_add;
)glsl";
}

namespace {

constexpr const char* kFragmentOpaque = R"glsl(
//@fragment
varying vec4 v_color;
varying vec2 v_uv;
void main() {
    gl_FragColor = texture2D(u_texture, v_uv) * v_color + vec4(v_add, 0.0);
}
)glsl";

constexpr const char* kFragmentFlat = R"glsl(
//@fragment
varying vec4 v_color;
varying vec2 v_uv;
void main() {
    gl_FragColor = vec4(v_color.rgb + v_add, v_color.a);
}
)glsl";

constexpr const char* kFragmentCutout = R"glsl(
//@fragment
varying vec4 v_color;
varying vec2 v_uv;
void main() {
    vec4 c = texture2D(u_texture, v_uv) * v_color;
    if (c.a < 0.5) discard;
    gl_FragColor = vec4(c.rgb + v_add, 1.0);
}
)glsl";

constexpr const char* kVertexLit = R"glsl(
//@vertex
varying vec4 v_color;
varying vec2 v_uv;
void main() {
    vec4 world = u_model * vec4(a_position, 1.0);
    if (a_normal.w > 0.0) world.xyz += musa_sway(world.xyz, a_normal.w * 2.0);
    v_color = musa_vertex_color(a_color, (u_model * vec4(a_normal.xyz, 0.0)).xyz);
    v_uv = a_uv;
    gl_Position = u_viewproj * world;
    MUSA_FOG(gl_Position.w)
}
)glsl";

constexpr const char* kVertexFoliage = R"glsl(
//@vertex
varying vec4 v_color;
varying vec2 v_uv;
void main() {
    vec4 world = u_model * vec4(a_position, 1.0);
    if (a_normal.w > 0.0) world.xyz += musa_sway(world.xyz, a_normal.w * 2.0);
    v_color = musa_foliage_color(a_color, (u_model * vec4(a_normal.xyz, 0.0)).xyz);
    v_uv = a_uv;
    gl_Position = u_viewproj * world;
    MUSA_FOG(gl_Position.w)
}
)glsl";

constexpr const char* kVertexShadow = R"glsl(
//@vertex
varying vec4 v_color;
varying vec2 v_uv;
void main() {
    vec4 clip = u_viewproj * vec4(a_position, 1.0);
    float f_ = clamp((clip.w - u_fog_range.x) / (u_fog_range.y - u_fog_range.x), 0.0, 1.0);
    v_add = vec3(0.0);
    v_color = vec4(a_color.rgb, a_color.a * (1.0 - f_));
    v_uv = a_uv;
    gl_Position = clip;
}
)glsl";

constexpr const char* kVertexTerrain = R"glsl(
//@vertex
varying vec4 v_color;
varying vec2 v_uv;
void main() {
    vec4 world = u_model * vec4(a_position, 1.0);
    float h = musa_height(world.xz);
    float hx = musa_height(world.xz + vec2(2.0, 0.0));
    float hz = musa_height(world.xz + vec2(0.0, 2.0));
    vec3 normal = normalize(vec3(h - hx, 2.0, h - hz));
    world.y += h;
    float patch = 0.86 + 0.14 * sin(world.x * 0.021 + 1.3) * sin(world.z * 0.017 + 0.4);
    v_color = musa_vertex_color(vec4(a_color.rgb * patch, a_color.a), normal);
    v_uv = a_uv;
    gl_Position = u_viewproj * world;
    MUSA_FOG(gl_Position.w)
}
)glsl";

constexpr const char* kVertexGround = R"glsl(
//@vertex
varying vec4 v_color;
varying vec2 v_uv;
void main() {
    vec4 world = u_model * vec4(a_position, 1.0);
    world.y += musa_height(world.xz);
    float rings = 0.5 + 0.5 * sin(length(world.xz) * 0.045);
    float patch = 0.82 + 0.1 * sin(world.x * 0.021 + 1.3) * sin(world.z * 0.017 + 0.4) + 0.08 * rings;
    v_color = musa_vertex_color(vec4(a_color.rgb * patch, 1.0), vec3(0.0, 1.0, 0.0));
    v_uv = world.xz;
    gl_Position = u_viewproj * world;
    MUSA_FOG(gl_Position.w)
}
)glsl";

constexpr const char* kFragmentGround = R"glsl(
//@fragment
varying vec4 v_color;
varying vec2 v_uv;
void main() {
    gl_FragColor = vec4(v_color.rgb + v_add, 1.0);
}
)glsl";

constexpr const char* kVertexHud = R"glsl(
//@vertex
varying vec4 v_color;
varying vec2 v_uv;
void main() {
    v_add = vec3(0.0);
    v_color = a_color;
    v_uv = a_uv;
    gl_Position = vec4(a_position.xy, -0.999, 1.0);
}
)glsl";

constexpr const char* kVertexBatch = R"glsl(
//@vertex
varying vec4 v_color;
varying vec2 v_uv;
void main() {
    float size = a_color.a * 64.0 * a_normal.z * 2.0;
    vec3 forward = normalize(vec3(a_position.x - u_camera.x, 0.0, a_position.z - u_camera.z));
    vec3 right = vec3(-forward.z, 0.0, forward.x);
    vec3 world = a_position + right * (a_normal.x * size * a_color.r * 2.0) + vec3(0.0, a_normal.y * size, 0.0);
    v_color = vec4(u_tint.rgb, 1.0);
    v_uv = a_uv;
    gl_Position = u_viewproj * vec4(world, 1.0);
    MUSA_FOG(gl_Position.w)
}
)glsl";

constexpr const char* kVertexBillboard = R"glsl(
//@vertex
varying vec4 v_color;
varying vec2 v_uv;
void main() {
    vec3 centre = u_model[3].xyz;
    float scale = length(u_model[0].xyz);
    vec3 forward = normalize(vec3(centre.x - u_camera.x, 0.0, centre.z - u_camera.z));
    vec3 right = vec3(-forward.z, 0.0, forward.x);
    vec3 world = centre + right * (a_position.x * scale) + vec3(0.0, a_position.y * scale, 0.0);
    v_color = vec4(a_color.rgb * u_tint.rgb, 1.0);
    v_uv = a_uv;
    gl_Position = u_viewproj * vec4(world, 1.0);
    MUSA_FOG(gl_Position.w)
}
)glsl";

}

std::string builtin_shader(assets::ShaderId id) {
    switch (id) {
        case assets::kShaderCutout: return std::string{kVertexFoliage} + kFragmentCutout;
        case assets::kShaderShadow: return std::string{kVertexShadow} + kFragmentFlat;
        case assets::kShaderBillboard: return std::string{kVertexBillboard} + kFragmentCutout;
        case assets::kShaderBatchBillboard: return std::string{kVertexBatch} + kFragmentOpaque;
        case assets::kShaderHud: return std::string{kVertexHud} + kFragmentFlat;
        case assets::kShaderFlat: return std::string{kVertexLit} + kFragmentFlat;
        case assets::kShaderGround: return std::string{kVertexGround} + kFragmentGround;
        case assets::kShaderTerrain: return std::string{kVertexTerrain} + kFragmentOpaque;
        default: return std::string{kVertexLit} + kFragmentOpaque;
    }
}

Result<assets::ShaderData> split_shader(std::string_view text) {
    constexpr std::string_view kVertex = "//@vertex", kFragment = "//@fragment";
    const std::size_t v = text.find(kVertex), f = text.find(kFragment);
    if (v == std::string_view::npos || f == std::string_view::npos) return failure("a shader file needs //@vertex and //@fragment sections");
    assets::ShaderData data;
    if (v < f) {
        data.vertex = std::string{text.substr(v + kVertex.size(), f - v - kVertex.size())};
        data.fragment = std::string{text.substr(f + kFragment.size())};
    } else {
        data.fragment = std::string{text.substr(f + kFragment.size(), v - f - kFragment.size())};
        data.vertex = std::string{text.substr(v + kVertex.size())};
    }
    return data;
}

}
