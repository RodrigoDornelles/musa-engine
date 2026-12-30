#ifdef GL_ES
precision highp float;
#endif
attribute vec3 a_position;
attribute vec4 a_normal;
attribute vec2 a_uv16;
#define a_uv (a_uv16 / 1024.0)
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
