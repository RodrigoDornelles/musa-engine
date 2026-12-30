varying vec4 v_color;
varying vec2 v_uv;
void main() {
    gl_FragColor = vec4(v_color.rgb, v_color.a * texture2D(u_texture, v_uv).a);
}
