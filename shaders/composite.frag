in vec2 uv;
layout(location = 0) out vec4 color;

uniform sampler2D uScene;
uniform sampler2D uBloom;
uniform float uExposure;
uniform float uBloomStrength;
uniform float uVignette;
uniform float uAspect;

// Filmic tone curve (Narkowicz's ACES fit).
vec3 filmic(vec3 x) { return clamp(x * (2.51 * x + 0.03) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }

vec3 encodeSrgb(vec3 c) {
    return mix(c * 12.92, 1.055 * pow(max(c, 1e-5), vec3(1.0 / 2.4)) - 0.055, step(0.0031308, c));
}

void main() {
    vec3 c = texture(uScene, uv).rgb + uBloomStrength * texture(uBloom, uv).rgb;
    vec2 q = (uv - 0.5) * vec2(uAspect, 1.0);
    c *= 1.0 / (1.0 + uVignette * dot(q, q));
    c = filmic(c * uExposure);
    // Dither to hide banding in dark gradients.
    float d = hash3(ivec3(gl_FragCoord.xy, 0), 3).x - 0.5;
    color = vec4(encodeSrgb(c) + d / 255.0, 1.0);
}
