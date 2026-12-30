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
