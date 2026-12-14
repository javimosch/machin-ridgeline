#version 330
//#common
uniform sampler3D uNoise;
in vec2 vNdc;
out vec4 oColor;
const float BASE = 1000.0, TOP = 1600.0;
float density(vec3 p) {
    vec3 q = p / 2600.0 + vec3(uTime * 0.002, 0.0, 0.0);
    float shape = texture(uNoise, q).r;
    float detail = texture(uNoise, q * 4.3).g;
    float h = (p.y - BASE) / (TOP - BASE);
    float profile = smoothstep(0.0, 0.15, h) * smoothstep(1.0, 0.35, h);
    return clamp((shape * profile - 0.42) * 3.0 - (1.0 - detail) * 0.35, 0.0, 1.0);
}
void main() {
    vec3 dir = normalize(uFwd + uRight * vNdc.x * uTan * uAspect + uUp * vNdc.y * uTan);
    vec3 color = skyColor(dir);
    color += SUN_COLOR * 3.0 * smoothstep(0.99975, 0.9999, dot(dir, SUN));
    if (dir.y > 0.02) {
        float t0 = (BASE - uEye.y) / dir.y, t1 = (TOP - uEye.y) / dir.y;
        float dt = min(t1 - t0, 3600.0) / 28.0;
        float t = t0 + dt * fract(52.98 * fract(dot(gl_FragCoord.xy, vec2(0.0671, 0.0058))));
        float trans = 1.0, mu = max(dot(dir, SUN), 0.0);
        vec3 light = vec3(0.0);
        for (int i = 0; i < 28 && trans > 0.03; i++, t += dt) {
            vec3 p = uEye + dir * t;
            float d = density(p);
            if (d <= 0.0) continue;
            float shade = density(p + SUN * 70.0) + density(p + SUN * 200.0);
            vec3 s = SUN_COLOR * exp(-shade * 1.6) * (0.55 + 0.9 * pow(mu, 8.0)) + vec3(0.20, 0.24, 0.36);
            float a = 1.0 - exp(-d * dt * 0.012);
            light += trans * a * s;
            trans *= 1.0 - a;
        }
        float far = exp(-t0 * 0.00007);
        color = mix(color, color * trans + light, far * smoothstep(0.02, 0.09, dir.y));
    }
    oColor = vec4(finish(color), 1.0);
}
