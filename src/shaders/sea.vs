#version 330
//#common
out vec3 vWorld;
void main() {
    vec2 corner = vec2((gl_VertexID & 1) * 2 - 1, (gl_VertexID & 2) - 1);
    vWorld = vec3(corner.x * 16000.0, 0.0, corner.y * 16000.0);
    gl_Position = project(vWorld);
}
