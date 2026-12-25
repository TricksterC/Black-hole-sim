// Thin accretion disk in the equatorial plane, on prograde circular orbits.

uniform float uSpin;
uniform float uDiskInner;
uniform float uDiskOuter;
uniform sampler2D uDiskTemperature;  // relative to the peak; see kerr::diskTemperature
uniform float uDiskKelvin;
uniform float uDiskBrightness;
uniform float uDiskOpacity;
uniform float uCinematic;  // 0: true Doppler contrast, 1: none
uniform float uTime;       // in units of GM/c^3, for light arriving now
uniform float uDelay;      // 1 to show gas as it was when its light left, or 0
uniform bool uFalling;     // in the coordinates of falling light; see kerrTurn

// Azimuth and time by which to look up the pattern of the gas at x, whose
// light took `delay` to arrive.
vec2 gasPlace(vec3 x, float r, float delay) {
    vec2 at = vec2(atan(x.y, x.x), uTime - delay);
    if (uFalling) at -= 2.0 * vec2(kerrTurn(r, uSpin), uDelay * kerrLag(r, uSpin));
    return at;
}

// Turbulent streaks carried around by the gas. Inner gas laps outer gas, which
// would wind the pattern up without limit, so two copies are faded in turn.
float streaks(float r, float phi, float omega, float time) {
    const float period = 90.0;
    float sum = 0.0;
    for (int k = 0; k < 2; ++k) {
        float t = time / period + 0.5 * float(k);
        float age = fract(t);
        float turned = phi - omega * (age - 0.5) * period;
        vec3 q = vec3(2.2 * cos(turned), 2.2 * sin(turned), 1.7 * r);
        int seed = 100 + 40 * k + int(mod(floor(t), 64.0)) * 7;
        sum += (1.0 - abs(2.0 * age - 1.0)) * fbm(q, 5, seed);
    }
    return sum;
}

// Light from gas at radius r and share s of the way out, where a photon has
// backward angular momentum lz. n is how bright its streak is, from 0 to 1.
vec3 gasGlow(float r, float s, float omega, float ut, float lz, float observed, float heat, float n) {
    // Redshift: photon energy at the camera over its energy in the gas frame.
    float gravity = observed / ut;
    float doppler = 1.0 / max(1.0 + omega * lz, 1e-3);
    float g = gravity * pow(doppler, 1.0 - uCinematic);
    float temperature = texture(uDiskTemperature, vec2(sqrt(s), 0.5)).r * g * heat;
    // Bolometric brightness of a black body goes as temperature^4.
    float power = temperature * temperature;
    power *= power;
    return uDiskBrightness * blackbody(uDiskKelvin * temperature) * power * (0.4 + 2.4 * n * n);
}

const float kBetween = 0.83;  // temperature between clouds, relative to theirs

float gasFade(float s, float n) {  // towards the inner and the ragged outer edge
    return smoothstep(0.0, 0.03, s) * (1.0 - smoothstep(0.55, 1.0, s + 0.35 * (n - 0.5)));
}

// A flat disk: adds its light where a ray crosses the plane at x with backward
// momentum p. `observed` is the photon's energy at the camera, and `delay` how
// long its light took to arrive.
void crossDisk(vec3 x, vec3 p, float observed, float delay, inout vec3 light, inout float clear) {
    float r = sqrt(max(dot(x.xy, x.xy) - uSpin * uSpin, 0.0));
    if (r < uDiskInner || r > uDiskOuter) return;
    float omega = 1.0 / (pow(r, 1.5) + uSpin);
    float s = (r - uDiskInner) / (uDiskOuter - uDiskInner);
    vec2 at = gasPlace(x, r, delay);
    float n = streaks(r, at.x, omega, at.y);
    float alpha = clamp(uDiskOpacity * gasFade(s, n), 0.0, 1.0);
    float heat = mix(kBetween, 1.0, smoothstep(0.22, 0.62, n));
    float lz = x.x * p.y - x.y * p.x;
    light += clear * alpha * gasGlow(r, s, omega, orbitClock(x, -uSpin, omega), lz, observed, heat, n);
    clear *= 1.0 - alpha;
}

// A disk with depth, filled with cloudy gas.
uniform float uThickness;  // height over radius far out, or 0 for a flat disk
uniform float uGasStep;    // distance between samples, in heights
uniform highp sampler3D uNoise;  // repeats every unit along each axis

// Half the thickness at radius r. The gas thins out towards the inner edge.
float gasHeight(float r) {
    return uThickness * r * (1.0 - 0.8 * sqrt(uDiskInner / max(r, uDiskInner)));
}

// Like streaks(), with depth, from a prepared noise texture. Returns how dense
// the gas is, and finer streaks of light and dark within it.
vec2 clouds(float r, float phi, float z, float omega, float time) {
    const float period = 90.0;
    vec2 sum = vec2(0.0);
    for (int k = 0; k < 2; ++k) {
        float t = time / period + 0.5 * float(k);
        float age = fract(t);
        float turned = phi - omega * (age - 0.5) * period;
        // Twisted, so that repeats of the texture do not line up.
        vec3 q = vec3(turned * 2.0 / (2.0 * PI) + 0.37 * r, 0.23 * r, 0.11 * z);
        q += hash3(ivec3(int(mod(floor(t), 64.0)), k, 7), 5);
        float fine = mix(texture(uNoise, q * vec3(2.0, 4.3, 1.7)).r, texture(uNoise, q * vec3(3.0, 13.7, 5.3)).r, 0.38);
        vec2 n = vec2(mix(texture(uNoise, q).r, fine, 0.42), fine);
        sum += (1.0 - abs(2.0 * age - 1.0)) * n;
    }
    return clamp(0.5 + vec2(2.4, 3.2) * (sum - 0.5), 0.0, 1.0);  // blending evens it out; undo that
}

// Adds the gas along a short stretch of a ray, from x0 to x1 but no further
// than `end` as a share of it. `next` carries the place of the next sample, in
// steps, from one stretch to the following. Returns where along the stretch the
// most light was added.
float crossGas(vec3 x0, vec3 x1, vec3 p0, vec3 p1, float delay0, float delay1, float end, float observed,
               inout float next, inout vec3 light, inout float clear) {
    float outer = max(length(x0), length(x1));
    if (min(length(x0.xy), length(x1.xy)) > uDiskOuter + 0.5) return 0.0;
    // Only look where the ray is low enough to be in the gas.
    float top = gasHeight(min(outer, uDiskOuter)), dz = x1.z - x0.z;
    float from = 0.0, to = end;
    if (abs(dz) > 1e-6) {
        float a = (-top - x0.z) / dz, b = (top - x0.z) / dz;
        from = max(from, min(a, b));
        to = min(to, max(a, b));
    } else if (abs(x0.z) > top) return 0.0;
    if (from >= to) return 0.0;

    float len = length(x1 - x0);
    float gap = max(uGasStep * gasHeight(max(min(min(length(x0), length(x1)), uDiskOuter), 1.05 * uDiskInner)), len / 32.0);
    float best = 0.0, where = from, t = from + next * gap / len;
    for (int i = 0; i < 32 && t < to; ++i, t += gap / len) {
        vec3 x = mix(x0, x1, t);
        float r = kerrRadius(x, uSpin);
        float h = x.z / gasHeight(r);
        if (r < uDiskInner || r > uDiskOuter || h * h > 1.0) continue;
        float omega = 1.0 / (pow(r, 1.5) + uSpin);
        float s = (r - uDiskInner) / (uDiskOuter - uDiskInner);
        vec2 at = gasPlace(x, r, mix(delay0, delay1, t));
        vec2 n = clouds(r, at.x, x.z, omega, at.y);
        // Clouds get sparser with height, which gives the disk an uneven top.
        // Below them a layer without holes hides whatever is behind the disk.
        float edge = 0.36 + 0.40 * h * h;
        float cloud = smoothstep(edge, edge + 0.28, n.x);
        float layer = 1.0 - smoothstep(0.35, 0.75, abs(h));
        float density = max(cloud, layer) * gasFade(s, n.x);
        if (density <= 0.0) continue;
        float alpha = 1.0 - exp(-5.0 * uDiskOpacity * density * gap / gasHeight(r));
        vec3 p = mix(p0, p1, t);
        float lz = x.x * p.y - x.y * p.x;
        // Gas is hottest in the middle, where the heat is made, and cooler
        // between the clouds.
        vec3 added = clear * alpha * gasGlow(r, s, omega, orbitClock(x, -uSpin, omega), lz, observed,
                                             (1.03 - 0.2 * h * h) * mix(kBetween, 1.0, smoothstep(0.1, 0.45, n.x)), n.y);
        light += added;
        clear *= 1.0 - alpha;
        float strength = dot(added, vec3(1.0));
        if (strength > best) { best = strength; where = t; }
        if (clear < 0.005) break;
    }
    next = clamp((t - to) * len / gap, 0.0, 1.0);
    return where;
}
