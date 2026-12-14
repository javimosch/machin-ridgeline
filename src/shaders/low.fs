#version 330
//#common
// The low cumulus: a raymarched slab after machin-clouds (Perlin-Worley bodies, Worley-eroded edges, light
// marched toward the sun), stopped by the scene's depth so ridges and aircraft stand in it.
uniform sampler3D uNoise;
uniform sampler2D uDepth;
in vec2 vNdc;
out vec4 oColor;
const float BASE = 360.0, TOP = 620.0, REACH = 5500.0;
float density(vec3 p, float fine, float lod) {
    float h = (p.y - BASE) / (TOP - BASE);
    if (h <= 0.0 || h >= 1.0) return 0.0;
    vec3 drift = vec3(uTime * 4.0, 0.0, uTime * 1.5);
    vec3 w = p + drift;
    // the noise sits mostly in 0.5..0.8: cut it high, so that clouds stand apart with open sky between
    float cover = smoothstep(0.70, 0.81, textureLod(uNoise, vec3(w.x, 0.0, w.z) / 3400.0, 0.0).r);
    float shape = textureLod(uNoise, w / 900.0, lod).r;
    float profile = smoothstep(0.0, 0.10, h) * smoothstep(1.0, 0.30, h);  // flat base, domed top
    float d = cover * profile * 0.55 + (shape - 0.66) * 1.5 - 0.33;
    if (d <= 0.0) return 0.0;
    if (fine > 0.5) {
        vec3 e = textureLod(uNoise, w / 260.0, lod + 1.0).gba;
        d -= (1.0 - dot(e, vec3(0.6, 0.3, 0.1))) * 0.16;
    }
    return clamp(d * 5.0, 0.0, 1.0);
}
void main() {
    vec3 dir = normalize(uFwd + uRight * vNdc.x * uTan * uAspect + uUp * vNdc.y * uTan);
    float z = texture(uDepth, vNdc * 0.5 + 0.5).r;
    float limit = z >= 1.0 ? REACH : min(0.16 / max(1.000005 - (z * 2.0 - 1.0), 1e-7) / dot(dir, uFwd), REACH);
    float a0 = (BASE - uEye.y) / dir.y, a1 = (TOP - uEye.y) / dir.y;
    float t0 = max(min(a0, a1), 0.0), t1 = min(max(a0, a1), limit);
    if (t1 <= t0) discard;
    float jitter = fract(52.98 * fract(dot(gl_FragCoord.xy, vec2(0.0671, 0.0058))));
    float step_ = clamp((t1 - t0) / 48.0, 14.0, 90.0);
    float t = t0 + step_ * jitter, trans = 1.0, mu = max(dot(dir, SUN), 0.0), seen = 0.0;
    vec3 light = vec3(0.0);
    for (int i = 0; i < 64 && t < t1 && trans > 0.02; i++) {
        vec3 p = uEye + dir * t;
        float lod = clamp(log2(t / 700.0), 0.0, 4.0);      // coarser far off, or it breaks into blocks
        float d = density(p, 1.0, lod);
        if (d > 0.0) {
            float shade = density(p + SUN * 40.0, 0.0, lod) + density(p + SUN * 120.0, 0.0, lod);
            float h = (p.y - BASE) / (TOP - BASE);
            vec3 s = SUN_COLOR * exp(-shade * 1.3) * (0.60 + 0.8 * pow(mu, 8.0)) + mix(vec3(0.16, 0.19, 0.28), vec3(0.42, 0.46, 0.58), h);
            float a = 1.0 - exp(-d * step_ * 0.030);
            if (seen == 0.0) seen = t;
            light += trans * a * s;
            trans *= 1.0 - a;
        }
        t += step_;
    }
    float alpha = (1.0 - trans) * (1.0 - smoothstep(REACH * 0.55, REACH, seen));
    if (alpha < 0.004) discard;
    vec3 color = light / max(1.0 - trans, 0.001);
    color = mix(color, skyColor(normalize(vec3(dir.x, max(dir.y, 0.03), dir.z))), 1.0 - exp(-seen * 0.00016));
    oColor = vec4(finish(color) * alpha, alpha);         // premultiplied
}
