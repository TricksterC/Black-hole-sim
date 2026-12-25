// The real night sky: stars from a catalog, and the glow of the Milky Way.

uniform sampler2D uBlackbody;  // color by log temperature, 1000 K to 40000 K
uniform sampler2D uStarCells;  // see StarGrid in src/sky.h
uniform sampler2D uStars;
uniform sampler2D uMilkyWay;   // square root of its light, around the z axis
uniform float uStarBrightness;
uniform float uPixelAngle;

vec3 blackbody(float kelvin) {
    float u = log(clamp(kelvin, 1000.0, 40000.0) / 1000.0) / log(40.0);
    return texture(uBlackbody, vec2(u, 0.5)).rgb;
}

vec3 starlight(vec3 dir, float footprint) {
    const float cells = 48.0;
    vec3 m = abs(dir);
    int face;
    vec3 q;  // the axis this cube face looks along comes last
    if (m.x >= m.y && m.x >= m.z) { face = dir.x > 0.0 ? 0 : 1; q = dir.yzx; }
    else if (m.y >= m.z) { face = dir.y > 0.0 ? 2 : 3; q = dir.xzy; }
    else { face = dir.z > 0.0 ? 4 : 5; q = dir.xyz; }
    ivec2 cell = ivec2(clamp((q.xy / abs(q.z) * 0.5 + 0.5) * cells, 0.0, cells - 1.0));
    ivec2 list = ivec2(texelFetch(uStarCells, ivec2(cell.x, face * int(cells) + cell.y), 0).xy);

    // Keep stars at least a pixel wide, and spread their light when lensing
    // squeezes many of them into one pixel.
    float base = uPixelAngle * 0.75;
    float width = clamp(0.6 * footprint, base, max(base, 0.0035));
    float spread = (base * base) / (width * width);
    int across = textureSize(uStars, 0).x;
    vec3 light = vec3(0.0);
    for (int i = 0; i < list.y; ++i) {
        int k = 2 * (list.x + i);
        vec3 offset = texelFetch(uStars, ivec2(k % across, k / across), 0).xyz - dir;
        float far = dot(offset, offset) / (width * width);
        if (far > 12.0) continue;
        light += texelFetch(uStars, ivec2((k + 1) % across, k / across), 0).rgb * exp(-0.5 * far);
    }
    return light * spread;
}

vec3 sky(vec3 dir, float footprint) {
    vec2 at = vec2(atan(dir.y, dir.x) / (2.0 * PI), asin(clamp(dir.z, -1.0, 1.0)) / PI + 0.5);
    float level = log2(max(footprint * float(textureSize(uMilkyWay, 0).x) / (2.0 * PI), 1.0));
    vec3 glow = textureLod(uMilkyWay, at, level).rgb;
    return (starlight(dir, footprint) + 0.45 * glow * glow) * uStarBrightness;
}
