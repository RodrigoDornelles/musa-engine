varying vec4 v_color;
varying vec2 v_uv;
void main() {
    gl_FragColor = texture2D(u_texture, v_uv) * v_color + vec4(v_add, 0.0);
}
