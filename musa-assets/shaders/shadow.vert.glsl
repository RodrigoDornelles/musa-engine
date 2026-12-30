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
