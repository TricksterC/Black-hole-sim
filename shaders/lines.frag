// Glowing light paths, with pulses that travel towards the eye at along = 0.

in vec2 vShape;
in float vAlong;
flat in float vKind;
flat in float vSeed;
layout(location = 0) out vec4 color;

uniform float uClock;  // seconds
uniform float uPixel;  // framebuffer pixels per design pixel

void main() {
    const vec3 sky = vec3(0.50, 0.72, 1.00);
    const vec3 disk = vec3(1.00, 0.70, 0.30);
    const vec3 dark = vec3(0.95, 0.30, 0.24);
    float perPixel = max(length(vec2(dFdx(vAlong), dFdy(vAlong))), 1e-6);

    if (vKind > 3.5) {
        float glow = exp(-6.0 * dot(vShape, vShape)) - 0.0025;
        color = vec4(disk * max(glow, 0.0) * 1.1, 0.0);
        return;
    }
    float across = abs(vShape.x) / uPixel;
    float line = 1.0 - smoothstep(0.4, 1.3, across);

    if (vKind > 2.5) {  // photon sphere
        float dash = smoothstep(0.42, 0.5, abs(fract(vAlong * 48.0) - 0.5) * 2.0);
        color = vec4(vec3(0.70, 0.74, 0.80) * line * dash * 0.55, 0.0);
        return;
    }
    if (vKind > 1.5) {  // no light comes this way: dashed, and still
        float dash = smoothstep(0.38, 0.5, abs(fract(vAlong * 2.2) - 0.5) * 2.0);
        // Dashes would shimmer where the path is seen end on.
        dash = mix(0.6, dash, smoothstep(0.35, 0.12, perPixel * 2.2 * uPixel));
        color = vec4(dark * line * dash * 0.8, 0.0);
        return;
    }

    vec3 tint = vKind > 0.5 ? disk : sky;
    const float spacing = 14.0;
    float phase = fract(vAlong / spacing + uClock * 0.42 + vSeed);
    float behind = phase * spacing;                       // head to here, outwards
    float ahead = (phase - 1.0) * spacing;
    float tail = exp(-behind * 0.55);
    vec2 head = vec2(min(behind, -ahead) / perPixel / uPixel, across);
    float spot = exp(-dot(head, head) / 14.0);
    float halo = exp(-across * across / 9.0);
    vec3 light = tint * (line * 0.55 + halo * 0.06);
    light += mix(tint, vec3(1.0), 0.6) * line * tail * 0.75;
    light += tint * halo * tail * 0.30 + mix(tint, vec3(1.0), 0.75) * spot * 0.9;
    color = vec4(light, 0.0);
}
