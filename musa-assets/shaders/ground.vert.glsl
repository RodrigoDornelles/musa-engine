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
