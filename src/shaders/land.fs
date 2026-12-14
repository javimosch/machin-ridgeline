#version 330
//#common
uniform sampler3D uNoise;
in vec3 vWorld, vNormal;
out vec4 oColor;
void main() {
    vec4 n = texture(uNoise, vWorld / 260.0);
    vec4 m = texture(uNoise, vWorld / 41.0);
    vec3 normal = normalize(vNormal + (m.gba - 0.5) * 0.9);
    float h = vWorld.y + (n.g - 0.5) * 60.0, flatness = normalize(vNormal).y;
    vec3 rock = mix(vec3(0.075, 0.078, 0.085), vec3(0.17, 0.15, 0.135), n.r);
    vec3 forest = mix(vec3(0.012, 0.035, 0.016), vec3(0.045, 0.085, 0.028), m.g);
    vec3 albedo = mix(rock, forest, smoothstep(0.70, 0.86, flatness) * smoothstep(330.0, 230.0, h));
    albedo = mix(albedo, vec3(0.62, 0.63, 0.68), smoothstep(390.0, 450.0, h) * smoothstep(0.55, 0.75, flatness));
    albedo = mix(vec3(0.20, 0.17, 0.11), albedo, smoothstep(1.0, 9.0, vWorld.y));
    float sun = max(dot(normal, SUN), 0.0);
    vec3 color = albedo * (SUN_COLOR * sun * 1.5 + vec3(0.16, 0.23, 0.40) * (0.6 + 0.4 * normal.y));
    oColor = vec4(finish(haze(color, vWorld)), 1.0);
}
