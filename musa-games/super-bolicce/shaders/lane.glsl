//@vertex
#ifdef GL_ES
uniform mediump vec2 u_fog_range;
#else
uniform vec2 u_fog_range;
#endif
uniform float u_haze;
varying vec2 v_uv;
varying vec4 v_color;
void main() {
    v_uv = a_uv;
    gl_Position = u_viewproj * (u_model * vec4(a_position, 1.0));
    float f = clamp((gl_Position.w - u_fog_range.x) / (u_fog_range.y - u_fog_range.x), 0.0, 1.0);
    v_color = vec4(a_color.rgb * (1.0 - f * u_haze), a_color.a);
}
//@fragment
varying vec2 v_uv;
varying vec4 v_color;
void main() {
    gl_FragColor = texture2D(u_texture, v_uv) * v_color * u_tint;
}
