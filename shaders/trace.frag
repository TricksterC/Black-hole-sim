// Follows one light ray per pixel backwards from the camera.
//
// Running time backwards turns a hole of spin +a into one of spin -a, so the
// tracer uses uTraceSpin = -spin. The ingoing coordinates then stay smooth as
// backward rays reach the horizon.

in vec2 uv;
layout(location = 0) out vec4 color;

uniform float uTraceSpin;
uniform float uHorizon;
uniform vec3 uCamera;
uniform vec4 uObserver;  // camera frame; see kerr::Frame
uniform vec4 uRight;
uniform vec4 uUp;
uniform vec4 uForward;
uniform vec2 uTanFov;
uniform vec2 uCenter;    // where the hole sits on screen
uniform vec2 uJitter;    // sub-pixel shift in uv, for smoothing over frames
uniform int uMaxSteps;
uniform float uStepScale;
uniform float uEscapeRadius;
uniform float uDelay;     // 1 to show gas as it was when its light left, or 0

// What to output; see Renderer::Trace.
uniform int uMode;
const int PICTURE = 0;
const int SHADOW = 1;  // white where light escapes
const int SOURCE = 2;  // what gives most of the light, as a Renderer::Source
// Gas dimmer than this does not stand out against the sky or the hole.
const float FAINT = 0.02;

void main() {
    vec3 d = normalize(vec3(((uv + uJitter) * 2.0 - 1.0 - uCenter) * uTanFov, 1.0));
    vec4 start = uObserver + d.x * uRight + d.y * uUp + d.z * uForward;
    // Photon energy here per unit energy far away: gravitational blueshift.
    float observed = -1.0 / start.w;
    vec3 x = uCamera;
    vec3 p = start.xyz * observed;

    bool escaped = false;
    vec3 light = vec3(0.0);
    float clear = 1.0;  // share of light not yet blocked by the disk
    // Time the light has been under way, beyond a straight trip from the middle.
    float age = -length(uCamera), clockRate = kerrClock(x, p, uTraceSpin);
    int crossings = 0;
    float source = 101.0, most = 0.0;  // for SOURCE; starts as the hole
    for (int i = 0; i < uMaxSteps; ++i) {
        float r = kerrRadius(x, uTraceSpin);
        if (r < uHorizon) break;
        if (r > uEscapeRadius && dot(x, p) > 0.0) { escaped = true; break; }
        vec3 x0 = x, p0 = p;
        float h = kerrStepSize(r, uHorizon, uStepScale);
        kerrStep(uTraceSpin, h, x, p);
        if (uMode == SHADOW) continue;
        float age0 = age, before = clockRate;
        clockRate = kerrClock(x, p, uTraceSpin);
        age += 0.5 * h * (before + clockRate);
        vec3 hull;
        float ship = hitShip(x0, x, hull);
        if ((x0.z > 0.0) != (x.z > 0.0)) {
            float t = x0.z / (x0.z - x.z);
            vec3 at = mix(x0, x, t);
            if (t < ship) {
                vec3 dark = light;
                crossDisk(at, mix(p0, p, t), observed, uDelay * mix(age0, age, t), light, clear);
                if (uMode == SOURCE && onDisk(at)) {
                    float added = dot(light - dark, vec3(0.2126, 0.7152, 0.0722));
                    if (added > most) { most = added; source = float(crossings); }
                    ++crossings;
                }
            }
        }
        if (ship < 1.5) {
            light += clear * hull;
            if (clear > 0.5) { most = 1e9; source = 102.0; }
            break;
        }
        if (clear < 0.005) break;
    }

    vec3 out_x, unused;
    kerrDerivative(x, p, uTraceSpin, out_x, unused);
    vec3 dir = escaped ? normalize(out_x) : vec3(0.0, 0.0, 1.0);
    float footprint = length(fwidth(dir)) * 0.7;

    if (uMode == SOURCE) {
        if (clear * FAINT > most) source = escaped ? 100.0 : 101.0;
        color = vec4(source, 0.0, 0.0, 1.0);
        return;
    }
    if (uMode == SHADOW) { color = vec4(vec3(escaped ? 1.0 : 0.0), 1.0); return; }
    if (escaped) light += clear * sky(dir, footprint) * pow(observed, 4.0);
    color = vec4(light, 1.0);
}
