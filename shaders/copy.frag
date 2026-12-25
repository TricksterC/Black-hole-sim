in vec2 uv;
layout(location = 0) out vec4 color;

uniform sampler2D uSource;

void main() { color = vec4(texture(uSource, uv).rgb, 1.0); }
