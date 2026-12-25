// The ring ship and lander, traced along the same bent rays as everything else,
// so gravity distorts them too. Lengths are in ring radii.

uniform bool uShip;
uniform vec3 uShipPosition;
uniform mat3 uShipAxes;     // columns: side, up, docking axis
uniform float uShipScale;
uniform vec2 uRingTurn;     // cos, sin
uniform vec2 uLanderTurn;
uniform float uLanderAt;    // along the docking axis
uniform float uJets;
uniform float uEngine;
uniform float uBlink;

const float RING_BOUND = 1.32;
const float LANDER_BOUND = 0.52;

vec3 turnZ(vec3 p, vec2 cs) { return vec3(cs.x * p.x + cs.y * p.y, cs.x * p.y - cs.y * p.x, p.z); }

float box(vec3 p, vec3 b, float r) {
    vec3 q = abs(p) - b + r;
    return length(max(q, 0.0)) + min(max(q.x, max(q.y, q.z)), 0.0) - r;
}
float rod(vec3 p, float halfLength, float r) {  // along z
    vec2 d = vec2(length(p.xy) - r, abs(p.z) - halfLength);
    return min(max(d.x, d.y), 0.0) + length(max(d, 0.0));
}

// Folds the ring into one of twelve modules; returns its number.
vec3 module(vec3 p, out float id) {
    float sector = 2.0 * PI / 12.0;
    id = floor(atan(p.y, p.x) / sector + 0.5);
    float a = id * sector;
    return turnZ(p, vec2(cos(a), sin(a)));
}

float ringShape(vec3 p) {
    float id;
    vec3 m = module(p, id);
    float odd = mod(id + 12.0, 2.0);
    float d = box(m - vec3(1.0, 0.0, 0.0), odd > 0.5 ? vec3(0.085, 0.19, 0.11) : vec3(0.12, 0.17, 0.155), 0.03);
    d = min(d, length(vec2(length(p.xy) - 1.0, p.z)) - 0.055);        // collar joining the modules
    d = min(d, rod(p, 0.24, 0.17));                                   // hub
    d = min(d, rod(p - vec3(0.0, 0.0, 0.31), 0.10, 0.085));           // docking port
    vec3 s = abs(p.x) > abs(p.y) ? p.xyz : p.yxz;                     // four spokes
    d = min(d, box(vec3(abs(s.x) - 0.55, s.y, s.z), vec3(0.42, 0.035, 0.035), 0.01));
    return d;
}

float landerShape(vec3 p) {  // nose towards -z
    float taper = 1.0 - 0.45 * smoothstep(0.15, -0.24, p.z);
    float d = box(vec3(p.x / taper, p.y / taper, p.z), vec3(0.15, 0.085, 0.21), 0.04) * 0.6;
    d = min(d, box(vec3(abs(p.x) - 0.19, p.y + 0.01, p.z - 0.06), vec3(0.055, 0.06, 0.15), 0.03));
    d = min(d, rod(vec3(abs(p.x) - 0.08, p.y, p.z - 0.23), 0.03, 0.045));
    return min(d, rod(p + vec3(0.0, 0.0, 0.23), 0.03, 0.055));
}

float shipShape(vec3 p, bool lander) { return lander ? landerShape(p) : ringShape(p); }

vec3 shipColor(vec3 p, vec3 view, vec3 toHole, bool lander) {
    const vec2 e = vec2(1.0, -1.0) * 0.0015;
    vec3 n = normalize(e.xyy * shipShape(p + e.xyy, lander) + e.yyx * shipShape(p + e.yyx, lander) +
                       e.yxy * shipShape(p + e.yxy, lander) + e.xxx * shipShape(p + e.xxx, lander));
    float id = 0.0;
    vec3 m = lander ? p * 2.0 : module(p, id);
    // Hull panels with thin seams.
    vec3 cell = m * vec3(16.0, 13.0, 14.0);
    vec3 seam = abs(fract(cell) - 0.5);
    float shade = 0.75 + 0.25 * hash3(ivec3(floor(cell)), 70 + int(id)).x;
    shade *= 1.0 - 0.35 * smoothstep(0.44, 0.49, max(seam.x, max(seam.y, seam.z)));
    vec3 hull = (lander ? vec3(0.62, 0.62, 0.60) : vec3(0.56, 0.55, 0.53)) * shade;

    // The disk is a huge warm lamp around the hole; the sky adds a little blue.
    vec3 lamp = blackbody(uDiskKelvin * 0.75) * min(uDiskBrightness, 3.0);
    float wrap = max(0.0, (dot(n, toHole) + 0.45) / 1.45);
    float shine = pow(max(dot(reflect(view, n), toHole), 0.0), 24.0);
    float rim = pow(1.0 - max(dot(-view, n), 0.0), 3.0);
    vec3 c = hull * (lamp * wrap * 0.75 + vec3(0.050, 0.060, 0.085)) + lamp * shine * 0.30 + lamp * rim * 0.10;

    // Windows and running lights.
    if (!lander && abs(m.x - 1.0) < 0.2 && abs(p.z) < 0.045) {
        float lit = step(0.35, hash3(ivec3(int(floor(m.y * 28.0)), int(id), 0), 81).x);
        c += vec3(1.0, 0.86, 0.62) * lit * smoothstep(0.32, 0.22, abs(fract(m.y * 28.0) - 0.5)) * step(abs(m.y), 0.14) * 0.9;
    }
    if (lander && p.z < -0.10 && p.y > 0.0) c += vec3(0.55, 0.75, 1.0) * 0.35 * smoothstep(0.08, 0.03, abs(p.x));
    if (!lander && length(p - vec3(0.0, 0.0, 0.41)) < 0.12) c += vec3(1.0, 0.25, 0.12) * uBlink;
    return c;
}

// Light from an exhaust plume along +z from `at`, seen along a ray that ends
// after `limit`. Only the segment holding the closest point counts it.
float plume(vec3 o, vec3 d, float limit, vec3 at, float size, float reach) {
    vec3 w = o - at;
    // Closest approach of the ray to the plume's axis.
    float b = d.z, denominator = max(1.0 - b * b, 1e-3);
    float s = clamp((w.z - b * dot(w, d)) / denominator, 0.0, reach);
    float t = dot(at + vec3(0.0, 0.0, s) - o, d);
    if (t < 0.0 || t > limit) return 0.0;
    vec3 gap = o + d * t - at - vec3(0.0, 0.0, s);
    float k = s / reach, width = size * (1.0 + 1.5 * k);
    return exp(-dot(gap, gap) / (width * width)) * (1.0 - k) * (1.0 - k);
}

// Distance along a unit ray to a ball at the origin; x > y if it misses.
vec2 ball(vec3 o, vec3 d, float radius) {
    float b = dot(o, d), h = b * b - dot(o, o) + radius * radius;
    if (h < 0.0) return vec2(1.0, 0.0);
    h = sqrt(h);
    return vec2(-b - h, -b + h);
}

// Tests the segment x0..x1 of a ray. Returns the share of the segment before
// the hull is hit, or 2 if it is missed, and adds the light of the exhausts.
// `near` is raised to 1 where the ships may be, since they move quickly.
float hitShip(vec3 x0, vec3 x1, out vec3 surface, inout vec3 glow, inout float near) {
    surface = vec3(0.0);
    vec3 o = (x0 - uShipPosition) * uShipAxes / uShipScale;
    vec3 d = (x1 - x0) * uShipAxes / uShipScale;
    float span = length(d);
    d /= span;
    // Everything, exhaust included, fits in one ball around the middle.
    vec2 all = ball(o - vec3(0.0, 0.0, 1.1), d, 3.2);
    if (all.x > all.y || all.y < 0.0 || all.x > span) return 2.0;

    vec3 toHole = normalize(-uShipPosition * uShipAxes);
    float best = span;
    bool hit = false;
    for (int part = 0; part < 2; ++part) {
        bool lander = part == 1;
        vec3 center = vec3(0.0, 0.0, lander ? uLanderAt : 0.0);
        vec2 range = ball(o - center, d, lander ? LANDER_BOUND : RING_BOUND);
        range = vec2(max(range.x, 0.0), min(range.y, best));
        if (range.x > range.y) continue;
        near = 1.0;
        vec2 turn = lander ? uLanderTurn : uRingTurn;
        vec3 from = turnZ(o - center, turn), along = turnZ(d, turn);
        float t = range.x;
        for (int i = 0; i < 56 && t < range.y; ++i) {
            float gap = shipShape(from + along * t, lander);
            if (gap < 0.0012) {
                best = t;
                hit = true;
                surface = shipColor(from + along * t, along, turnZ(toHole, turn), lander);
                break;
            }
            t += gap * 0.9;
        }
    }

    if (uEngine + uJets > 0.0) {
        vec3 center = vec3(0.0, 0.0, uLanderAt);
        vec3 from = turnZ(o - center, uLanderTurn), along = turnZ(d, uLanderTurn);
        float reach = 0.35 + 1.1 * uEngine;
        float thrust = plume(from, along, best, vec3(0.08, 0.0, 0.27), 0.045, reach) +
                      plume(from, along, best, vec3(-0.08, 0.0, 0.27), 0.045, reach);
        // Jets fire in opposite pairs to start or stop a roll.
        const vec3 flip = vec3(1.0, 1.0, -1.0);
        float side = plume(from.xzy, along.xzy, best, vec3(0.2, 0.06, 0.05), 0.022, 0.22) +
                     plume(from.xzy * flip, along.xzy * flip, best, vec3(-0.2, 0.06, 0.05), 0.022, 0.22);
        vec3 fire = vec3(0.55, 0.75, 1.0) * thrust * uEngine * 3.0 + vec3(0.85, 0.92, 1.0) * side * uJets * 0.9;
        glow += fire;
        if (dot(fire, vec3(1.0)) > 0.02) near = 1.0;
    }
    return hit ? best / span : 2.0;
}
