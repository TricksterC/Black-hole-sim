// Adds a new, slightly shifted frame to the picture built up from earlier ones.
// The frame may be smaller than the picture. Each of its samples then counts
// mostly for the pixels it falls on, so detail builds up over several frames.
in vec2 uv;
layout(location = 0) out vec4 color;

uniform sampler2D uSource;
uniform vec2 uJitter;   // how far this frame's samples are shifted, in uv
uniform vec2 uSize;     // of the picture, in pixels
uniform float uFresh;   // the new frame's share
uniform float uGather;  // 0 while the view moves, 1 when still

void main() {
    vec2 traced = vec2(textureSize(uSource, 0));
    vec2 at = uv - uJitter;
    vec2 nearest = (floor(at * traced) + 0.5) / traced;
    vec2 away = (at - nearest) * uSize;
    float ratio = traced.x / uSize.x;
    float gather = uGather * smoothstep(1.0, 0.8, ratio);
    float share = uFresh * mix(1.0, 1.7 * exp(-1.1 * dot(away, away)), gather);
    color = vec4(texture(uSource, at).rgb, min(share, 1.0));
}
