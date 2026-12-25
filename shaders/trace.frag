// Follows one light ray per pixel backwards from the camera.
//
// Running time backwards turns a hole of spin +a into one of spin -a, so the
// tracer uses uTraceSpin = -spin. The ingoing coordinates then stay smooth as
// backward rays reach the horizon.
//
// A falling viewer may be inside, where only the coordinates of the real hole
// work. Then uTraceSpin = +spin, p is that of the arriving light, and steps go
// backwards along it. Here it is rays at the horizon that need care: light that
// leaves it takes forever, so p grows without limit and the ray is given up.

in vec2 uv;
layout(location = 0) out vec4 color;

uniform float uTraceSpin;
uniform float uHorizon;
uniform float uInnerOrbit;  // the closest that light can circle; nothing below it turns back
uniform vec3 uCamera;
uniform vec4 uObserver;  // camera frame; see kerr::Frame
uniform vec4 uRight;
uniform vec4 uUp;
uniform vec4 uForward;
uniform vec2 uTanFov;
uniform vec2 uCenter;    // where the hole sits on screen
uniform vec2 uJitter;    // sub-pixel shift in uv, for smoothing over frames
uniform float uDither;    // changes every frame, to blend samples in the gas
uniform int uMaxSteps;
uniform float uStepScale;
uniform float uEscapeRadius;
uniform float uShiftAtRest;  // blueshift of light where a fall started
uniform float uAgeStart;  // time added to that which light has been under way

// What to output; see Renderer::Trace.
uniform int uMode;
const int PICTURE = 0;
const int SHADOW = 1;  // white where light escapes
const int SOURCE = 2;  // what gives most of the light, and how far along the ray it is

const float DISK = 0.0, SKY = 1.0, HOLE = 2.0, SHIP = 3.0;  // as in Renderer::Source
// Gas dimmer than this does not stand out against the sky or the hole.
const float FAINT = 0.02;

void main() {
    vec3 d = normalize(vec3(((uv + uJitter) * 2.0 - 1.0 - uCenter) * uTanFov, 1.0));
    vec4 start = uObserver + d.x * uRight + d.y * uUp + d.z * uForward;
    // Photon energy here per unit energy far away: gravitational blueshift.
    float observed = -1.0 / start.w;
    vec3 x = uCamera;
    vec3 p = start.xyz * observed;
    // The viewer's own motion shifts light too, and is softened like the gas's.
    if (uFalling) observed = uShiftAtRest * pow(max(observed / uShiftAtRest, 1e-3), 1.0 - uCinematic);

    // Light that no path connects to the outside: seen only from within.
    bool sealed = uFalling && (start.w >= 0.0 || (length(uCamera) < 4.0 && kerrRadius(x, uTraceSpin) < uHorizon &&
        uHorizon * uHorizon + uSpin * uSpin <= uSpin * (x.x * p.y - x.y * p.x)));
    bool outside = false;
    float way = uFalling ? -1.0 : 1.0, before_r = 0.0;

    bool escaped = false;
    vec3 light = vec3(0.0);
    float clear = 1.0;  // share of light not yet blocked by the disk
    // Time the light has been under way, beyond a straight trip from the middle.
    float age = uAgeStart, clockRate = kerrClock(x, p, uTraceSpin);
    float along = 0.0, brightest = 0.0, place = 0.0;  // for SOURCE
    bool hitsShip = false;
    // Spread the first sample in the gas evenly among neighboring pixels.
    float next = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))) + uDither);
    for (int i = 0; i < uMaxSteps && !sealed; ++i) {
        float r = kerrRadius(x, uTraceSpin);
        if (uFalling) {
            outside = outside || r > uHorizon;
            if (outside && r < before_r && (r < uInnerOrbit || dot(p, p) > 1e4)) break;
            before_r = r;
        } else if (r < uHorizon) break;
        if (r > uEscapeRadius && way * dot(x, p) > 0.0) { escaped = true; break; }
        vec3 x0 = x, p0 = p;
        float h = uFalling ? fallStepSize(r, uHorizon, p, uStepScale) : kerrStepSize(r, uHorizon, uStepScale);
        kerrStep(uTraceSpin, way * h, x, p);
        if (uMode == SHADOW) continue;
        float age0 = age, before = clockRate;
        clockRate = kerrClock(x, p, uTraceSpin);
        age += 0.5 * h * (before + clockRate);
        vec3 hull;
        float ship = hitShip(x0, x, hull);
        float end = min(ship, 1.0), at = 0.0;
        float delay0 = uDelay * age0, delay1 = uDelay * age;
        vec3 dark = light;
        if (uThickness > 0.0) {
            at = crossGas(x0, x, way * p0, way * p, delay0, delay1, end, observed, next, light, clear);
        } else if ((x0.z > 0.0) != (x.z > 0.0)) {
            at = x0.z / (x0.z - x.z);
            if (at < end) crossDisk(mix(x0, x, at), way * mix(p0, p, at), observed, mix(delay0, delay1, at), light, clear);
        }
        float added = dot(light - dark, vec3(0.2126, 0.7152, 0.0722));
        if (added > brightest) { brightest = added; place = along + at * h; }
        if (ship < 1.5) {
            light += clear * hull;
            hitsShip = clear > 0.5;
            if (hitsShip) place = along + ship * h;
            break;
        }
        along += h;
        if (clear < 0.005) break;
    }

    vec3 out_x, unused;
    kerrDerivative(x, p, uTraceSpin, out_x, unused);
    vec3 dir = escaped ? normalize(way * out_x) : vec3(0.0, 0.0, 1.0);
    float footprint = length(fwidth(dir)) * 0.7;

    if (uMode == SOURCE) {
        float disk = dot(light, vec3(0.2126, 0.7152, 0.0722));
        float source = hitsShip ? SHIP : disk > clear * FAINT ? DISK : escaped ? SKY : HOLE;
        color = vec4(source, place, 0.0, 1.0);
        return;
    }
    if (uMode == SHADOW) { color = vec4(vec3(escaped ? 1.0 : 0.0), 1.0); return; }
    if (escaped) light += clear * sky(dir, footprint) * pow(observed, 4.0);
    color = vec4(light, 1.0);
}
