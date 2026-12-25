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

bool onDisk(vec3 x) {
    float r = sqrt(max(dot(x.xy, x.xy) - uSpin * uSpin, 0.0));
    return r > uDiskInner && r < uDiskOuter;
}

// Adds the disk's light where a ray crosses the plane at x with backward
// momentum p. `observed` is the photon's energy at the camera, and `delay` how
// long its light took to arrive.
void crossDisk(vec3 x, vec3 p, float observed, float delay, inout vec3 light, inout float clear) {
    float r = sqrt(max(dot(x.xy, x.xy) - uSpin * uSpin, 0.0));
    if (r < uDiskInner || r > uDiskOuter) return;

    // Redshift: photon energy at the camera over its energy in the gas frame.
    float root = pow(r, 1.5);
    float omega = 1.0 / (root + uSpin);
    float ut = (1.0 + uSpin / root) / sqrt(max(1.0 - 3.0 / r + 2.0 * uSpin / root, 1e-4));
    float backwardLz = x.x * p.y - x.y * p.x;
    float gravity = observed / ut;
    float doppler = 1.0 / max(1.0 + omega * backwardLz, 1e-3);
    float g = gravity * pow(doppler, 1.0 - uCinematic);

    float s = (r - uDiskInner) / (uDiskOuter - uDiskInner);
    float temperature = texture(uDiskTemperature, vec2(sqrt(s), 0.5)).r * g;

    float n = streaks(r, atan(x.y, x.x), omega, uTime - delay);
    float density = smoothstep(0.22, 0.62, n) * (1.0 - smoothstep(0.55, 1.0, s + 0.35 * (n - 0.5)));
    density *= smoothstep(0.0, 0.03, s);
    float alpha = clamp(uDiskOpacity * density, 0.0, 1.0);

    // Bolometric brightness of a black body goes as temperature^4.
    float power = temperature * temperature;
    power *= power;
    vec3 glow = blackbody(uDiskKelvin * temperature) * power * (0.4 + 1.2 * n * n * 2.0);
    light += clear * alpha * uDiskBrightness * glow;
    clear *= 1.0 - alpha;
}
