// A tiny ring ship hanging just above the disk, a nod to Interstellar. It is
// traced along the same bent rays as everything else. Lengths inside it are in
// ring radii.

const vec3 SHIP_POSITION = vec3(12.7, 2.3, 0.95);
const float SHIP_SCALE = 0.21;
const float SHIP_BOUND = 1.25;

float box(vec3 p, vec3 b) {
    vec3 q = abs(p) - b;
    return length(max(q, 0.0)) + min(max(q.x, max(q.y, q.z)), 0.0);
}

float shipShape(vec3 p) {  // the ring lies in the xy plane
    // Fold the ring into one of its twelve modules.
    float sector = 2.0 * PI / 12.0;
    float a = floor(atan(p.y, p.x) / sector + 0.5) * sector;
    vec3 m = vec3(cos(a) * p.x + sin(a) * p.y, cos(a) * p.y - sin(a) * p.x, p.z);
    float d = box(m - vec3(1.0, 0.0, 0.0), vec3(0.13, 0.13, 0.13));
    d = min(d, length(vec2(length(p.xy) - 0.96, p.z)) - 0.05);
    // Hub, docked craft and a single pair of spokes.
    vec3 h = vec3(0.83 * p.x + 0.56 * p.y, 0.83 * p.y - 0.56 * p.x, p.z);
    d = min(d, box(h, vec3(0.20, 0.13, 0.20)));
    d = min(d, box(vec3(h.x, abs(h.y) - 0.22, h.z), vec3(0.13, 0.05, 0.10)));
    return min(d, box(h, vec3(0.95, 0.035, 0.035)));
}

// Tests the segment x0..x1 of a ray. Returns the share of the segment before
// the hull is hit, or 2 if it is missed.
float hitShip(vec3 x0, vec3 x1, out vec3 surface) {
    surface = vec3(0.0);
    vec3 o = (x0 - SHIP_POSITION) / SHIP_SCALE, d = (x1 - x0) / SHIP_SCALE;
    float span = length(d);
    d /= span;
    float b = dot(o, d), h = b * b - dot(o, o) + SHIP_BOUND * SHIP_BOUND;
    if (h < 0.0) return 2.0;
    h = sqrt(h);
    float t = max(-b - h, 0.0), end = min(-b + h, span);

    // The ring faces outwards, with a slight tilt.
    const mat3 axes = mat3(vec3(-0.178, 0.984, 0.0), vec3(-0.187, -0.034, 0.982), vec3(0.966, 0.175, 0.190));
    vec3 from = o * axes, along = d * axes;
    for (int i = 0; i < 48 && t < end; ++i) {
        vec3 p = from + along * t;
        float gap = shipShape(p);
        if (gap < 0.003) {
            const vec2 e = vec2(1.0, -1.0) * 0.004;
            vec3 n = normalize(e.xyy * shipShape(p + e.xyy) + e.yyx * shipShape(p + e.yyx) +
                               e.yxy * shipShape(p + e.yxy) + e.xxx * shipShape(p + e.xxx));
            // Mostly a silhouette, with a little warm light from the disk below.
            float lit = max(0.0, 0.5 - 0.5 * dot(axes * n, vec3(0.6, 0.0, 0.8)));
            surface = vec3(0.020, 0.019, 0.020) + blackbody(uDiskKelvin * 0.75) * uDiskBrightness * lit * 0.045;
            return t / span;
        }
        t += gap;
    }
    return 2.0;
}
