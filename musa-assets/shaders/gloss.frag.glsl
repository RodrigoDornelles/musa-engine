uniform sampler2D u_matcap;
varying vec4 v_color;
varying vec2 v_uv;
varying vec3 v_matcap;
varying vec3 v_normal;
varying vec3 v_halfway;
varying vec3 v_shine;
void main() {
    float facing = max(dot(normalize(v_normal), normalize(v_halfway)), 0.0);
    vec3 shine = v_shine * pow(facing, 40.0) + texture2D(u_matcap, v_matcap.xy).rgb * v_matcap.z;
    gl_FragColor = texture2D(u_texture, v_uv) * v_color + vec4(v_add + shine, 0.0);
}
