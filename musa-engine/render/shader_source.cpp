#include "musa-engine/render/shader_source.hpp"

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
    float h = max(a_position.y, 0.0) * length(u_model[1].xyz);
    float phase = u_time * 2.1 + world.x * 0.31 + world.z * 0.23;
    float gust = 0.55 + 0.45 * sin(phase);
    vec3 flutter = vec3(sin(phase * 1.9), 0.0, cos(phase * 1.6)) * 0.35;
    return (u_wind * gust + flutter) * (h * weight * 0.008);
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

const char* default_shader() {
    return R"glsl(
//@vertex
varying vec3 v_normal;
varying vec2 v_uv;
varying vec4 v_color;
varying float v_depth;
void main() {
    vec4 world = u_model * vec4(a_position, 1.0);
    world.xyz += musa_sway(world.xyz, a_normal.w * 2.0);
    v_normal = (u_model * vec4(a_normal.xyz, 0.0)).xyz;
    v_uv = a_uv;
    v_color = a_color;
    gl_Position = u_viewproj * world;
    v_depth = gl_Position.w;
}
//@fragment
varying vec3 v_normal;
varying vec2 v_uv;
varying vec4 v_color;
varying float v_depth;
void main() {
    vec4 lit = musa_lit(texture2D(u_texture, v_uv) * v_color * u_tint, v_normal);
    gl_FragColor = vec4(musa_fog(lit.rgb, v_depth), lit.a);
}
)glsl";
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
