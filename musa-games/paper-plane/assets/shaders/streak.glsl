//@vertex
varying vec2 v_uv;
varying vec4 v_color;
varying float v_depth;
void main() {
    v_uv = a_uv;
    v_color = a_color;
    gl_Position = u_viewproj * (u_model * vec4(a_position, 1.0));
    v_depth = gl_Position.w;
}
//@fragment
uniform float u_softness;
varying vec2 v_uv;
varying vec4 v_color;
varying float v_depth;
void main() {
    float along = sin(v_uv.x * 3.14159);
    float across = sin(v_uv.y * 3.14159);
    float alpha = pow(along * across, u_softness) * v_color.a;
    gl_FragColor = vec4(musa_fog(v_color.rgb, v_depth), alpha);
}
