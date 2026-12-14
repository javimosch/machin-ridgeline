#version 330
uniform vec4 uColor;
in vec2 vUv;
out vec4 oColor;
void main() {
    float fall = max(1.0 - length(vUv), 0.0);
    oColor = vec4(uColor.rgb * uColor.a * fall * fall, 1.0);
}
