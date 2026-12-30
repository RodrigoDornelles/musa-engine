varying vec4 v_color;
varying vec2 v_uv;
void main() {
    v_add = vec3(0.0);
    v_color = a_color;
    v_uv = a_uv;
    gl_Position = vec4(a_position.xy, -0.999, 1.0);
}
