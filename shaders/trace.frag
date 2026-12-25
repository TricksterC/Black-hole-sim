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
uniform int uMaxSteps;
uniform float uStepScale;
uniform float uEscapeRadius;
uniform bool uShadowOnly;  // white where light escapes, for the render test

void main() {
    vec3 d = normalize(vec3((uv * 2.0 - 1.0) * uTanFov, 1.0));
    vec4 start = uObserver + d.x * uRight + d.y * uUp + d.z * uForward;
    // Photon energy here per unit energy far away: gravitational blueshift.
    float observed = -1.0 / start.w;
    vec3 x = uCamera;
    vec3 p = start.xyz * observed;

    bool escaped = false;
    for (int i = 0; i < uMaxSteps; ++i) {
        float r = kerrRadius(x, uTraceSpin);
        if (r < uHorizon) break;
        if (r > uEscapeRadius && dot(x, p) > 0.0) { escaped = true; break; }
        kerrStep(uTraceSpin, kerrStepSize(r, uHorizon, uStepScale), x, p);
    }

    vec3 out_x, unused;
    kerrDerivative(x, p, uTraceSpin, out_x, unused);
    vec3 dir = escaped ? normalize(out_x) : vec3(0.0, 0.0, 1.0);
    float footprint = length(fwidth(dir)) * 0.7;

    if (uShadowOnly) { color = vec4(vec3(escaped ? 1.0 : 0.0), 1.0); return; }
    vec3 light = vec3(0.0);
    if (escaped) light += sky(dir, footprint) * pow(observed, 4.0);
    color = vec4(light, 1.0);
}
