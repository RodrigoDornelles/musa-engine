varying vec4 v_color;
varying vec2 v_uv;
void main() {
    vec4 c = texture2D(u_texture, v_uv) * v_color;
    if (c.a < 0.5) discard;
    gl_FragColor = vec4(c.rgb + v_add, 1.0);
}
