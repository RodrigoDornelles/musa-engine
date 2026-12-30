varying vec4 v_color;
varying vec2 v_uv;
void main() {
    vec4 world = u_model * vec4(a_position, 1.0);
    float h = musa_height(world.xz);
    float hx = musa_height(world.xz + vec2(2.0, 0.0));
    float hz = musa_height(world.xz + vec2(0.0, 2.0));
    vec3 normal = normalize(vec3(h - hx, 2.0, h - hz));
    world.y += h;
    float patch = 0.86 + 0.14 * sin(world.x * 0.021 + 1.3) * sin(world.z * 0.017 + 0.4);
    v_color = musa_vertex_color(vec4(a_color.rgb * patch, a_color.a), normal);
    v_uv = a_uv;
    gl_Position = u_viewproj * world;
    MUSA_FOG(gl_Position.w)
}
