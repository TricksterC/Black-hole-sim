in vec2 uv;
layout(location = 0) out vec4 color;

uniform sampler2D uSource;
uniform vec2 uTexel;
uniform bool uFirst;

// Averages a 4x4 texel area with four bilinear reads. On the first level each
// read is weighted down by brightness, so single hot pixels do not flicker.
void main() {
    vec4 sum = vec4(0.0);
    for (int i = 0; i < 4; ++i) {
        vec2 o = vec2(float(i & 1), float(i >> 1)) * 2.0 - 1.0;
        vec3 c = texture(uSource, uv + o * uTexel).rgb;
        float w = uFirst ? 1.0 / (1.0 + max(c.r, max(c.g, c.b))) : 1.0;
        sum += vec4(min(c, 60.0) * w, w);
    }
    color = vec4(sum.rgb / sum.w, 1.0);
}
