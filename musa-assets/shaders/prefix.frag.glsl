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
