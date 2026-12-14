#version 330
//#common
// Slopes come from machin-ocean's FFT cascades (directed-ocean's simulation), tiled at three scales.
uniform sampler2DArray uDetail;
in vec3 vWorld;
out vec4 oColor;
void main() {
    vec3 n = vec3(0.0, 1.0, 0.0);
    const float LEN[3] = float[3](384.0, 72.0, 13.5);
    for (int i = 0; i < 3; i++) {
        vec3 s = normalize(texture(uDetail, vec3(vWorld.xz / LEN[i], float(i))).xyz);
        n += vec3(s.x, s.y - 1.0, s.z);
    }
    n = normalize(n);
    vec3 view = normalize(uEye - vWorld);
    float fresnel = 0.02 + 0.98 * pow(1.0 - clamp(dot(n, view), 0.0, 1.0), 5.0);
    vec3 r = reflect(-view, n);
    r.y = abs(r.y);
    vec3 color = mix(vec3(0.006, 0.033, 0.045), skyColor(r) * 0.55, fresnel);
    color += SUN_COLOR * pow(max(dot(r, SUN), 0.0), 250.0) * 2.0;
    oColor = vec4(finish(haze(color, vWorld)), 1.0);
}
