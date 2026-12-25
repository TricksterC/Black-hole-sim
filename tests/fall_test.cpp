// Checks the fall and what the falling viewer sees.
// Usage: fall_test <path|same|sky> [spin]. Exits with 77 (skipped) when a graphics context is needed and missing.
#include "fall.h"

#include <cstdlib>
#include <cstring>

#include "check.h"
#include "renderer.h"
#include "window.h"

using glm::dvec3;
using glm::dvec4;

namespace {

dvec3 start(double r, double inclinationDegrees) {
    const double t = glm::radians(inclinationDegrees);
    return r * dvec3(std::sin(t), 0, std::cos(t));
}

void path() {
    // Without spin, falling from rest follows a cycloid: r = r0 (1 + cos n) / 2.
    const double r0 = 28;
    const Fall plain(start(r0, 70), 0);
    for (double r : {20.0, 6.0, 2.0, 0.5}) {
        const double n = std::acos(2 * r / r0 - 1);
        near(plain.atRadius(r).ownTime, std::sqrt(r0 * r0 * r0 / 8) * (n + std::sin(n)), 1e-3, "own time, no spin");
    }
    for (double spin : {0.0, 0.5, 0.9, 0.998}) {
        const Fall fall(start(r0, 80), spin);
        double last = 1e9, own = -1, far = -1;
        for (double t = 0; t <= Fall::kSeconds; t += 0.05) {
            const Fall::Moment m = fall.at(t);
            check(m.r < last + 1e-9 && m.ownTime > own - 1e-9 && m.farTime > far - 1e-5, "the fall only goes on");
            last = m.r;
            own = m.ownTime;
            far = m.farTime;
            const dvec4 u = kerr::lower(m.x, m.u, spin);
            near(dot(u, m.u), -1, 1e-6, "falls slower than light");
            near(u.w, kerr::lower(fall.at(0).x, fall.at(0).u, spin).w, 1e-6, "energy conserved");
        }
        near(fall.at(Fall::kHorizonAt).r, kerr::horizon(spin), 1e-4, "horizon reached when planned");
        near(fall.at(0).r, kerr::radius(start(r0, 80), spin), 1e-6, "starts where the camera was");
        check(last > kerr::innerHorizon(spin) && last < kerr::horizon(spin), "ends inside");
    }
}

// The camera at rest, seen through both tracers, gives one picture.
void same() {
    Renderer renderer;
    const glm::ivec2 size(480, 270);
    for (float spin : {0.0f, 0.9f, 0.998f}) {
        for (float distance : {28.0f, 7.0f}) {
            Settings s;
            s.spin = spin;
            s.stepScale = 0.05f;
            s.maxSteps = 1200;
            OrbitCamera camera;
            camera.set(75, distance);
            camera.jump();
            renderer.faller.reset();
            renderer.trace(s, camera, 100, size);
            const auto want = renderer.readTrace();
            const Fall fall(camera.position(), spin);
            const Fall::Moment m = fall.at(0);
            renderer.faller = {m.x, fall.frame(m, 0, 0), fall.startRadius(), fall.shiftAtRest(), s.fovDegrees};
            renderer.trace(s, camera, 100, size);
            const auto got = renderer.readTrace();
            int differ = 0;
            double sum = 0;
            for (size_t i = 0; i < want.size(); ++i) {
                const double a = want[i].g, b = got[i].g;
                const double off = std::abs(a - b) / (0.1 + std::max(a, b));
                sum += off;
                differ += off > 0.25;
            }
            std::printf("spin %.3f from %2.0f: %.2f%% of pixels differ, on average by %.4f\n", spin, distance,
                        100.0 * differ / want.size(), sum / want.size());
            check(differ < 0.02 * want.size() && sum < 0.02 * want.size(), "both tracers agree at rest");
        }
    }
}

// Whether light arriving at x with physical momentum p, for unit energy, came
// from far away: nothing may stop it between there and here.
bool fromSky(dvec3 x, dvec3 p, double a) {
    const double r0 = kerr::radius(x, a), lz = kerr::angularMomentum(x, p);
    const double k = kerr::carter(x, p, a) + (lz - a) * (lz - a), rh = kerr::horizon(a);
    const auto potential = [&](double r) {
        const double t = r * r + a * a - a * lz;
        return t * t - (r * r - 2 * r + a * a) * k;
    };
    const auto open = [&](double from, double to) {
        const double factor = std::pow(to / from, 1 / 1500.0);
        double r = from;
        for (int i = 1; i <= 1500; ++i) if (potential(r *= factor) < 0) return false;
        return true;
    };
    if (!open(r0, 1e4)) return false;
    if (r0 < rh) return rh * rh + a * a - a * lz > 0;
    // Outside, light on its way in came straight from afar; light on its way
    // out must have turned somewhere below.
    dvec3 dx, dp;
    kerr::derivative(x, p, a, dx, dp);
    dvec3 y = x + 1e-6 * dx;
    return kerr::radius(y, a) < r0 || !open(rh * 1.0001, r0);
}

void sky(float spin) {
    Renderer renderer;
    const glm::ivec2 size(150, 150);
    Settings s;
    s.spin = spin;
    const Fall fall(start(28, 80), spin);
    for (double seconds : {10.0, 20.0, 24.0, 26.0, 31.0, 34.5}) {
        const Fall::Moment m = fall.at(seconds);
        for (double yaw : {0.0, 1.5}) {
            const kerr::Frame f = fall.frame(m, yaw, 0.2);
            renderer.faller = {m.x, f, fall.startRadius(), fall.shiftAtRest(), 100};
            renderer.trace(s, OrbitCamera{}, 0, size, Renderer::Trace::Shadow);
            const auto pixels = renderer.readTrace();
            const glm::dvec2 tangent = Framing{}.tangent(100, size);
            int light = 0, wrong = 0;
            for (int j = 0; j < size.y; ++j) {
                for (int i = 0; i < size.x; ++i) {
                    const glm::dvec2 uv = (glm::dvec2(i, j) + 0.5) / glm::dvec2(size) * 2.0 - 1.0;
                    const dvec3 d = normalize(dvec3(uv * tangent, 1));
                    const dvec4 p = f.observer - d.x * f.right - d.y * f.up - d.z * f.forward;
                    const bool want = p.w < 0 && fromSky(m.x, dvec3(p) / -p.w, spin);
                    light += want;
                    wrong += want != (pixels[size_t(j) * size.x + i].x > 0.5f);
                }
            }
            std::printf("spin %.3f, r %6.3f (horizon %.3f), turned %.1f: sky %5d px, %d px differ\n", spin, m.r,
                        kerr::horizon(spin), yaw, light, wrong);
            check(wrong <= 25, "the sky ends where it should");
        }
    }
    // Known: at the horizon of a hole without spin, falling from far away, the
    // dark part is 2 atan(2 / sqrt(27)) = 42.1 degrees from its middle.
    const Fall far(start(3000, 80), 0);
    const Fall::Moment m = far.atRadius(1.99999);
    const kerr::Frame f = far.frame(m, 0, 0);
    double lo = 0, hi = 3;
    for (int i = 0; i < 40; ++i) {
        const double angle = (lo + hi) / 2;
        const dvec4 p = f.observer - std::cos(angle) * f.forward - std::sin(angle) * f.right;
        (p.w < 0 && fromSky(m.x, dvec3(p) / -p.w, 0) ? hi : lo) = angle;
    }
    near(glm::degrees(lo), 42.1, 0.2, "dark part at the horizon");
}

}  // namespace

int main(int argc, char** argv) {
    const char* name = argc > 1 ? argv[1] : "";
    if (!std::strcmp(name, "path")) {
        path();
        return failures;
    }
    if (!openWindow(64, 64, false)) return 77;
    if (!std::strcmp(name, "same")) same();
    else if (!std::strcmp(name, "sky")) sky(argc > 2 ? float(std::atof(argv[2])) : 0.9f);
    else check(false, "known test name");
    check(glGetError() == GL_NO_ERROR, "no OpenGL errors");
    return failures;
}
