#define real float
#define OUT(T) out T
#define INOUT(T) inout T

const float PI = 3.14159265358979;

// PCG-style integer hash: three well-mixed values in [0, 1).
vec3 hash3(ivec3 cell, int seed) {
    uvec3 v = uvec3(cell) + uvec3(uint(seed) * 7919u, uint(seed) * 104729u, uint(seed) * 1299709u);
    v = v * 1664525u + 1013904223u;
    v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
    v ^= v >> 16u;
    v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
    return vec3(v >> 8u) / 16777216.0;
}

float noise(vec3 p, int seed) {
    ivec3 i = ivec3(floor(p));
    vec3 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    vec4 low, high;
    for (int k = 0; k < 4; ++k) {
        ivec3 o = ivec3(k & 1, k >> 1, 0);
        low[k] = hash3(i + o, seed).x;
        high[k] = hash3(i + o + ivec3(0, 0, 1), seed).x;
    }
    vec4 v = mix(low, high, f.z);
    vec2 w = mix(v.xz, v.yw, f.x);
    return mix(w.x, w.y, f.y);
}

// Layered noise in [0, 1], averaging 0.5.
float fbm(vec3 p, int octaves, int seed) {
    float sum = 0.0, weight = 0.5, total = 0.0;
    for (int i = 0; i < octaves; ++i) {
        sum += weight * noise(p, seed + i);
        total += weight;
        weight *= 0.5;
        p = p * 2.03 + 17.3;
    }
    return sum / total;
}
