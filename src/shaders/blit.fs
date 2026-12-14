#version 330
uniform sampler2D uImage;
in vec2 vNdc;
out vec4 oColor;
void main() { oColor = texture(uImage, vNdc * 0.5 + 0.5); }
