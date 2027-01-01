uniform vec4 u_tint;
uniform float u_flip;
uniform vec3 u_light_dir;
uniform vec3 u_light_color;
uniform vec3 u_ambient;
uniform vec3 u_ground;
uniform vec3 u_fog_color;
uniform vec2 u_fog_range;
varying vec3 v_add;
#define MUSA_FOG(depth) { float f_ = clamp(((depth) - u_fog_range.x) / (u_fog_range.y - u_fog_range.x), 0.0, 1.0); v_color.rgb *= 1.0 - f_; v_add = u_fog_color * f_; }
vec4 musa_vertex_color(vec4 color, vec3 normal) {
    vec3 n = normalize(vec3(normal.x, normal.y * (1.0 - 2.0 * u_flip), normal.z));
    float diffuse = max(dot(n, u_light_dir) + 0.2, 0.0) * 0.8333;
    vec3 sky = mix(u_ground, u_ambient, n.y * 0.5 + 0.5);
    return vec4(color.rgb * u_tint.rgb * (sky + u_light_color * diffuse), color.a * u_tint.a);
}
vec4 musa_foliage_color(vec4 color, vec3 normal) {
    float diffuse = abs(dot(normalize(vec3(normal.x, normal.y * (1.0 - 2.0 * u_flip), normal.z)), u_light_dir));
    return vec4(color.rgb * u_tint.rgb * (u_ambient + u_light_color * diffuse), color.a * u_tint.a);
}
