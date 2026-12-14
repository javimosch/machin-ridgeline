#version 330
//#common
uniform float uInside;
in vec3 vWorld, vNormal, vColor;
out vec4 oColor;
void main() {
    if (max(vColor.r, max(vColor.g, vColor.b)) > 1.0) { oColor = vec4(finish(vColor), 1.0); return; }
    vec3 n = normalize(vNormal), view = normalize(uEye - vWorld);
    if (dot(n, view) < 0.0) n = -n;
    float sun = max(dot(n, SUN), 0.0);
    float shine = pow(max(dot(reflect(-SUN, n), view), 0.0), 30.0);
    vec3 color = vColor * (SUN_COLOR * sun + vec3(0.30, 0.38, 0.55) * (0.6 + 0.4 * n.y)) + SUN_COLOR * shine * 0.12;
    if (uInside > 0.5) color += vColor * 0.25 + skyColor(reflect(-view, n)) * pow(1.0 - clamp(dot(n, view), 0.0, 1.0), 3.0) * 0.08;
    else color = haze(color, vWorld);
    oColor = vec4(finish(color), 1.0);
}
