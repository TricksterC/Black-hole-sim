// Procedural sky: stars on a cube-map grid plus a faint Milky Way band.

uniform sampler2D uBlackbody;  // color by log temperature, 1000 K to 40000 K
uniform float uStarBrightness;
uniform float uPixelAngle;

vec3 blackbody(float kelvin) {
    float u = log(clamp(kelvin, 1000.0, 40000.0) / 1000.0) / log(40.0);
    return texture(uBlackbody, vec2(u, 0.5)).rgb;
}

vec3 starLayer(vec3 dir, float cells, float chance, float footprint, int seed) {
    vec3 m = abs(dir);
    int face;
    vec3 q;  // (u, v, major axis)
    if (m.x >= m.y && m.x >= m.z) { face = dir.x > 0.0 ? 0 : 1; q = dir.yzx; }
    else if (m.y >= m.z) { face = dir.y > 0.0 ? 2 : 3; q = dir.xzy; }
    else { face = dir.z > 0.0 ? 4 : 5; q = dir.xyz; }
    vec2 st = q.xy / abs(q.z) * cells;
    vec2 cell = floor(st);
    vec3 h = hash3(ivec3(cell, face), seed);
    if (h.z > chance) return vec3(0.0);
    vec3 k = hash3(ivec3(cell, face), seed + 50);
    vec2 star = cell + 0.2 + 0.6 * h.xy;
    vec3 at = normalize(vec3(star / cells, sign(q.z)));
    vec3 offset = at - normalize(vec3(st / cells, sign(q.z)));

    // Keep stars at least a pixel wide, and spread their light when lensing
    // squeezes many of them into one pixel.
    float base = uPixelAngle * 0.75;
    float width = max(base, 0.6 * footprint);
    float light = exp(-0.5 * dot(offset, offset) / (width * width)) * (base * base) / (width * width);
    float magnitude = 0.12 / pow(k.x + 0.012, 0.9);
    return light * magnitude * blackbody(2800.0 + 11000.0 * k.y * k.y);
}

vec3 sky(vec3 dir, float footprint) {
    vec3 light = starLayer(dir, 28.0, 0.5, footprint, 1) * 1.6
               + starLayer(dir, 75.0, 0.6, footprint, 2) * 0.55;

    // Milky Way: a tilted band with dust lanes and a brighter center.
    const vec3 pole = vec3(0.4558, 0.3907, 0.7998);
    const vec3 center = vec3(-0.8712, 0.0843, 0.4836);
    float height = dot(dir, pole);
    float cloud = fbm(dir * 3.5, 5, 11);
    float dust = fbm(dir * 7.0 + 5.0, 5, 23);
    float band = exp(-pow(height + 0.12 * (cloud - 0.5), 2.0) * 28.0);
    float bulge = 0.35 + 0.65 * pow(0.5 + 0.5 * dot(dir, center), 3.0);
    float lane = 1.0 - 0.85 * smoothstep(0.42, 0.68, dust) * exp(-height * height * 90.0);
    vec3 tint = mix(vec3(0.36, 0.46, 0.75), vec3(0.95, 0.72, 0.5), bulge * cloud);
    light += tint * band * bulge * lane * (0.25 + 1.5 * cloud * cloud) * 0.13;
    return light * uStarBrightness;
}
