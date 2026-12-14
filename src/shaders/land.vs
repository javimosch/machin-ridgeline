#version 330
//#common
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
out vec3 vWorld, vNormal;
void main() { vWorld = aPos; vNormal = aNormal; gl_Position = project(aPos); }
