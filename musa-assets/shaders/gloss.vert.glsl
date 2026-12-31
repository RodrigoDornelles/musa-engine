uniform float u_specular;
uniform float u_matcap_on;
uniform vec3 u_right;
uniform vec3 u_above;
varying vec4 v_color;
varying vec2 v_uv;
varying vec3 v_matcap;
varying vec3 v_normal;
varying vec3 v_halfway;
varying vec3 v_shine;
void main() {
    vec4 world = u_model * vec4(a_position, 1.0);
    vec3 normal = (u_model * vec4(a_normal.xyz, 0.0)).xyz;
    v_color = musa_vertex_color(a_color, normal);
    v_uv = a_uv;
    gl_Position = u_viewproj * world;
    MUSA_FOG(gl_Position.w)
    float keep = 1.0 - clamp((gl_Position.w - u_fog_range.x) / (u_fog_range.y - u_fog_range.x), 0.0, 1.0);
    vec3 n = normalize(normal);
    vec3 lit = vec3(n.x, n.y * (1.0 - 2.0 * u_flip), n.z);
    vec3 forward = cross(u_above, u_right);
    vec3 light = u_light_dir - forward * (2.0 * max(dot(u_light_dir, forward), 0.0));
    light = normalize(vec3(light.x, light.y * 0.35 * (1.0 - 2.0 * u_flip), light.z));
    v_normal = n;
    v_halfway = normalize(light + normalize(u_camera - world.xyz));
    v_shine = u_light_color * (u_specular * 1.6 * keep * clamp(dot(lit, vec3(light.x, light.y * (1.0 - 2.0 * u_flip), light.z)) * 4.0, 0.0, 1.0));
    v_matcap = vec3(0.5 + 0.5 * dot(n, u_right), 0.5 - 0.5 * dot(n, u_above), u_matcap_on * keep);
}
