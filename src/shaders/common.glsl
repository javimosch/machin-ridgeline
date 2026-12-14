uniform vec3 uEye, uRight, uUp, uFwd;
uniform float uTan, uAspect, uTime;
const vec3 SUN = normalize(vec3(-0.55, 0.32, 0.77));
const vec3 SUN_COLOR = vec3(1.9, 1.25, 0.72);
vec3 skyColor(vec3 d) {
    float up = clamp(d.y, 0.0, 1.0);
    vec3 c = mix(vec3(0.62, 0.50, 0.44), vec3(0.07, 0.16, 0.34), pow(up, 0.5));
    float s = max(dot(d, SUN), 0.0);
    return c + SUN_COLOR * (0.10 * pow(s, 6.0) + 0.35 * pow(s, 120.0));
}
vec3 haze(vec3 color, vec3 world) {
    vec3 rel = world - uEye;
    float dist = length(rel);
    vec3 dir = rel / max(dist, 0.001);
    float amount = 1.0 - exp(-dist * 0.00011 * (1.0 + exp(-max(world.y, 0.0) / 120.0)));
    return mix(color, skyColor(normalize(vec3(dir.x, max(dir.y, 0.03), dir.z))), amount);
}
vec4 toScreen(vec3 rel) {   // camera space (right, up, forward) to clip space, near 0.08 m, far 30 km
    return vec4(rel.x / (uTan * uAspect), rel.y / uTan, rel.z * 1.000005 - 0.16, rel.z);
}
vec4 project(vec3 world) {
    vec3 r = world - uEye;
    return toScreen(vec3(dot(r, uRight), dot(r, uUp), dot(r, uFwd)));
}
vec3 finish(vec3 x) {
    x = clamp(x * (2.51 * x + 0.03) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
    return pow(x, vec3(1.0 / 2.2));
}
