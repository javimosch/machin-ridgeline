#version 330
//#common
// a soft capsule from uA to uB, always facing the camera
uniform vec3 uA, uB;
uniform float uRadius;
out vec2 vUv;
out float vLen;
void main() {
    vec3 a = uA - uEye, b = uB - uEye;
    a = vec3(dot(a, uRight), dot(a, uUp), dot(a, uFwd));
    b = vec3(dot(b, uRight), dot(b, uUp), dot(b, uFwd));
    vec2 axis = b.xy / max(b.z, 0.1) - a.xy / max(a.z, 0.1);
    vec2 along = length(axis) > 1e-5 ? normalize(axis) : vec2(1.0, 0.0);
    vec2 side = vec2(-along.y, along.x);
    float end = float(gl_VertexID / 2), s = float(gl_VertexID & 1) * 2.0 - 1.0;
    vec3 p = mix(a, b, end);
    p.xy += (along * (end * 2.0 - 1.0) + side * s) * uRadius;
    vUv = vec2(end * 2.0 - 1.0, s);
    gl_Position = toScreen(p);
}
