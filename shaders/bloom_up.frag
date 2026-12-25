in vec2 uv;
layout(location = 0) out vec4 color;

uniform sampler2D uSource;
uniform vec2 uTexel;

// 3x3 tent filter; blended additively onto the next larger level.
void main() {
    vec3 sum = vec3(0.0);
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x)
            sum += texture(uSource, uv + vec2(x, y) * uTexel).rgb * float((2 - abs(x)) * (2 - abs(y)));
    color = vec4(sum / 16.0, 1.0);
}
