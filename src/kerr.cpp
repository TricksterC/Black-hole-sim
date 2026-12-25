#include "kerr.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace kerr {
namespace {
namespace shared {
using vec3 = glm::dvec3;
using real = double;
using glm::clamp;
using glm::dot;
using std::abs;
using std::atan;
using std::log;
using std::sqrt;
inline double max(double a, double b) { return a > b ? a : b; }
inline double min(double a, double b) { return a < b ? a : b; }
#define OUT(T) T&
#define INOUT(T) T&
#include "../shaders/kerr.glsl"
#undef OUT
#undef INOUT
}  // namespace shared
}  // namespace

double horizon(double a) { return 1 + std::sqrt(1 - a * a); }

double innerHorizon(double a) { return 1 - std::sqrt(1 - a * a); }

double isco(double a) {
    const double z1 = 1 + std::cbrt(1 - a * a) * (std::cbrt(1 + a) + std::cbrt(1 - a));
    const double z2 = std::sqrt(3 * a * a + z1 * z1);
    return 3 + z2 - std::copysign(std::sqrt((3 - z1) * (3 + z1 + 2 * z2)), a);
}

double photonOrbit(double a) { return 2 * (1 + std::cos(2.0 / 3 * std::acos(-a))); }

double polarPhotonOrbit(double a) {
    // Root of r^3 - 3 r^2 + a^2 r + a^2, where the critical orbit has Lz = 0.
    double lo = 2, hi = 3.5;
    for (int i = 0; i < 60; ++i) {
        const double r = (lo + hi) / 2;
        (r * r * r - 3 * r * r + a * a * r + a * a < 0 ? lo : hi) = r;
    }
    return lo;
}

double radius(glm::dvec3 x, double a) { return shared::kerrRadius(x, a); }

void derivative(glm::dvec3 x, glm::dvec3 p, double a, glm::dvec3& dx, glm::dvec3& dp) {
    shared::kerrDerivative(x, p, a, dx, dp);
}

void step(double a, double h, glm::dvec3& x, glm::dvec3& p) { shared::kerrStep(a, h, x, p); }

double clock(glm::dvec3 x, glm::dvec3 p, double a) { return shared::kerrClock(x, p, a); }

double orbitClock(glm::dvec3 x, double a, double omega) { return shared::orbitClock(x, a, omega); }

double stepSize(double r, double a, double stepScale) {
    return shared::kerrStepSize(r, horizon(a), stepScale);
}

double fallStepSize(double r, double a, glm::dvec3 p, double stepScale) {
    return shared::fallStepSize(r, horizon(a), p, stepScale);
}

double turn(double r, double a) { return shared::kerrTurn(r, a); }

double lag(double r, double a) { return shared::kerrLag(r, a); }

namespace {

struct Metric {
    double f;
    glm::dvec3 l;  // l_t = 1
};

Metric metric(glm::dvec3 x, double a) {
    const double r = radius(x, a), A = r * r + a * a;
    return {2 * r * r * r / (r * r * r * r + a * a * x.z * x.z),
            {(r * x.x + a * x.y) / A, (r * x.y - a * x.x) / A, x.z / r}};
}

}  // namespace

double hamiltonian(glm::dvec3 x, glm::dvec3 p, double a) {
    const Metric m = metric(x, a);
    const double L = 1 + dot(m.l, p);
    return 0.5 * (dot(p, p) - 1 - m.f * L * L);
}

double angularMomentum(glm::dvec3 x, glm::dvec3 p) { return x.x * p.y - x.y * p.x; }

double carter(glm::dvec3 x, glm::dvec3 p, double a) {
    // p_theta^2 + cos^2 (Lz^2 / sin^2 - a^2), written to stay finite on the axis:
    // with w = (x px + y py), rho^2 = x^2 + y^2, w^2 + Lz^2 = rho^2 (px^2 + py^2).
    const double r = radius(x, a), A = r * r + a * a;
    const double cos2 = x.z * x.z / (r * r), sin2 = 1 - cos2;
    const double w = x.x * p.x + x.y * p.y;
    return cos2 * A * (p.x * p.x + p.y * p.y) - 2 * x.z * w * p.z + r * r * sin2 * p.z * p.z -
           a * a * cos2;
}

glm::dvec4 atRest(glm::dvec3 x, double a) { return glm::dvec4(0, 0, 0, 1) / std::sqrt(1 - metric(x, a).f); }

glm::dvec4 lower(glm::dvec3 x, glm::dvec4 v, double a) {
    const Metric m = metric(x, a);
    const glm::dvec4 l(m.l, 1.0);
    return glm::dvec4(glm::dvec3(v), -v.w) + m.f * dot(l, v) * l;
}

Frame staticFrame(glm::dvec3 x, glm::dvec3 right, glm::dvec3 up, glm::dvec3 forward, double a) {
    return movingFrame(x, atRest(x, a), right, up, forward, a);
}

Frame movingFrame(glm::dvec3 x, glm::dvec4 u, glm::dvec3 right, glm::dvec3 up, glm::dvec3 forward, double a) {
    auto lower = [&](glm::dvec4 v) { return kerr::lower(x, v, a); };
    // Gram-Schmidt with the curved metric, starting from the observer's motion.
    std::vector<glm::dvec4> basis;
    auto add = [&](glm::dvec3 direction) {
        glm::dvec4 v(direction, 0.0);
        v += dot(lower(u), v) * u;
        for (const glm::dvec4& e : basis) v -= dot(lower(e), v) * e;
        v /= std::sqrt(dot(lower(v), v));
        basis.push_back(v);
        return lower(v);
    };
    Frame frame;
    frame.observer = lower(u);
    frame.forward = add(forward);
    frame.right = add(right);
    frame.up = add(up);
    return frame;
}

bool captured(double r0, double lz, double q, double a) {
    const double rh = horizon(a), k = q + (lz - a) * (lz - a);
    auto potential = [&](double r) {
        const double t = r * r + a * a - a * lz;
        return t * t - (r * r - 2 * r + a * a) * k;
    };
    // The ray is captured unless the potential turns negative on the way in.
    constexpr int n = 4000;
    for (int i = 1; i < n; ++i) {
        const double s = double(i) / n;
        if (potential(rh + (r0 - rh) * s * s) < 0) return false;
    }
    return true;
}

double diskFlux(double r, double a) {
    const double r0 = isco(a);
    if (r <= r0) return 0;
    // The closed form has a removable singularity at zero spin.
    if (std::abs(a) < 1e-5) a = 1e-5;
    const double x = std::sqrt(r), x0 = std::sqrt(r0);
    const double third = std::acos(a) / 3, pi3 = std::numbers::pi / 3;
    const double root[3] = {2 * std::cos(third - pi3), 2 * std::cos(third + pi3), -2 * std::cos(third)};
    double sum = x - x0 - 1.5 * a * std::log(x / x0);
    for (int i = 0; i < 3; ++i) {
        const double xi = root[i], xj = root[(i + 1) % 3], xk = root[(i + 2) % 3];
        sum -= 3 * (xi - a) * (xi - a) / (xi * (xi - xj) * (xi - xk)) * std::log((x - xi) / (x0 - xi));
    }
    return std::max(0.0, sum / (r * r * (x * x * x - 3 * x + 2 * a)));
}

std::vector<float> diskTemperature(double a, double outer, int n) {
    const double inner = isco(a);
    double peak = 0;
    for (int i = 1; i < 2000; ++i) {
        const double s = i / 2000.0;
        peak = std::max(peak, diskFlux(inner * (1 + 9 * s * s), a));
    }
    std::vector<float> out(n);
    for (int i = 0; i < n; ++i) {
        const double s = double(i) / (n - 1);
        out[i] = float(std::pow(diskFlux(inner + (outer - inner) * s * s, a) / peak, 0.25));
    }
    return out;
}

}  // namespace kerr
