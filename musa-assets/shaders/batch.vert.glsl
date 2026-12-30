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
