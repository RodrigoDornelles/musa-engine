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
