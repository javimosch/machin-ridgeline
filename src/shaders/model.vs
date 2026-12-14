#version 330
//#common
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aColor;
// model axes: x forward, y up, z right
uniform vec3 uPos, uX, uY, uZ;
uniform float uScale;
out vec3 vWorld, vNormal, vColor;
void main() {
    vWorld = uPos + (uX * aPos.x + uY * aPos.y + uZ * aPos.z) * uScale;
    vNormal = uX * aNormal.x + uY * aNormal.y + uZ * aNormal.z;
    vColor = aColor;
    gl_Position = project(vWorld);
}
