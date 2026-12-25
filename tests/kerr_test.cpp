// Usage: kerr_test <formulas|conservation|capture|deflection|disk|delay>
#include "kerr.h"

#include <cstring>
#include <random>

#include "check.h"

using glm::dvec3;
using glm::dvec4;

namespace {

// Matches the "High" quality step of the app.
constexpr double kStep = 0.11;

struct Ray {
    dvec3 x, p;
};

// Photon seen by a static observer at x, at the given angles from straight
// towards the hole.
Ray aim(dvec3 x, double a, double alpha, double beta) {
    const dvec3 forward = -normalize(x);
    const dvec3 right = normalize(cross(forward, dvec3(0, 0, 1)));
    const kerr::Frame f = kerr::staticFrame(x, right, cross(right, forward), forward, a);
    const dvec3 d = normalize(dvec3(std::tan(alpha), std::tan(beta), 1));
    const dvec4 p = f.observer + d.x * f.right + d.y * f.up + d.z * f.forward;
    return {x, dvec3(p) / -p.w};
}

bool falls(Ray ray, double a, double stepScale, double escape) {
    const double rh = kerr::horizon(a);
    for (int i = 0; i < 20000; ++i) {
        const double r = kerr::radius(ray.x, a);
        if (r < rh) return true;
        if (r > escape) return false;
        kerr::step(a, kerr::stepSize(r, a, stepScale), ray.x, ray.p);
    }
    return true;
}

dvec3 at(double r, double inclinationDegrees) {
    const double t = glm::radians(inclinationDegrees);
    return {r * std::sin(t), 0, r * std::cos(t)};
}

void formulas() {
    near(kerr::isco(0), 6, 1e-12, "isco, no spin");
    near(kerr::isco(0.998), 1.2370, 1e-4, "isco, a = 0.998");
    near(kerr::isco(-1), 9, 1e-9, "isco, retrograde maximal");
    near(kerr::photonOrbit(0), 3, 1e-12, "photon orbit, no spin");
    near(kerr::photonOrbit(-1), 4, 1e-9, "photon orbit, retrograde maximal");
    near(kerr::polarPhotonOrbit(0), 3, 1e-9, "polar photon orbit, no spin");
    near(kerr::polarPhotonOrbit(1), 1 + std::sqrt(2.0), 1e-9, "polar photon orbit, maximal spin");
    near(kerr::horizon(0), 2, 1e-12, "horizon, no spin");

    // A photon placed on the equatorial photon orbit has no radial force:
    // this ties the integrator to the exact Kerr formulas for both directions.
    for (double a : {0.0, 0.5, 0.9, 0.998}) {
        for (double sign : {1.0, -1.0}) {
            const double r = kerr::photonOrbit(sign * a);
            const double omega = sign / (std::pow(r, 1.5) + sign * a);
            const double lz = 1 / omega;
            // Solve for the momentum at x = (sqrt(r^2 + a^2), 0, 0) with p_phi = lz
            // and dr/ds = 0, using Newton steps on p_x.
            const dvec3 x(std::sqrt(r * r + a * a), 0, 0);
            dvec3 p(0, lz / x.x, 0), dx, dp;
            for (int i = 0; i < 50; ++i) {
                kerr::derivative(x, p, a, dx, dp);
                const double v = dx.x;
                dvec3 q = p, dx2;
                q.x += 1e-6;
                kerr::derivative(x, q, a, dx2, dp);
                p.x -= v / ((dx2.x - v) / 1e-6);
            }
            near(kerr::hamiltonian(x, p, a), 0, 1e-9, "photon orbit is null");
            dvec3 y = x, k = p;
            for (int i = 0; i < 400; ++i) kerr::step(a, 0.0005, y, k);
            near(kerr::radius(y, a), r, 1e-6, "photon orbit stays circular");
        }
    }

    // The frame gives null photons with unit measured energy.
    const Ray ray = aim(at(10, 70), 0.9, 0.3, -0.2);
    near(kerr::hamiltonian(ray.x, ray.p, 0.9), 0, 1e-12, "camera ray is null");
}

void conservation() {
    std::mt19937 rng(1);
    std::uniform_real_distribution<double> angle(-0.35, 0.35), incl(5, 175);
    double worstH = 0, worstL = 0, worstQ = 0;
    for (double a : {0.0, 0.5, 0.9, 0.998}) {
        for (int n = 0; n < 500; ++n) {
            Ray ray = aim(at(30, incl(rng)), a, angle(rng), angle(rng));
            const double lz = kerr::angularMomentum(ray.x, ray.p), q = kerr::carter(ray.x, ray.p, a);
            for (int i = 0; i < 600; ++i) {
                const double r = kerr::radius(ray.x, a);
                if (r < kerr::horizon(a) || r > 60) break;
                worstH = std::max(worstH, std::abs(kerr::hamiltonian(ray.x, ray.p, a)));
                worstL = std::max(worstL, std::abs(kerr::angularMomentum(ray.x, ray.p) - lz));
                worstQ = std::max(worstQ, std::abs(kerr::carter(ray.x, ray.p, a) - q) / (1 + std::abs(q)));
                kerr::step(a, kerr::stepSize(r, a, 0.02), ray.x, ray.p);
            }
        }
    }
    std::printf("worst drift: H %.2g, Lz %.2g, Q %.2g\n", worstH, worstL, worstQ);
    near(worstH, 0, 1e-4, "light stays light-like");
    near(worstL, 0, 1e-4, "angular momentum conserved");
    near(worstQ, 0, 1e-4, "Carter constant conserved");
}

void capture() {
    // Shadow size without spin: impact parameter 3 sqrt(3), which a static
    // observer at r sees at sin(angle) = b sqrt(1 - 2/r) / r.
    for (double r : {15.0, 100.0}) {
        double lo = 0, hi = 1;
        for (int i = 0; i < 40; ++i) {
            const double mid = (lo + hi) / 2;
            (falls(aim(at(r, 90), 0, mid, 0), 0, kStep, 1.1 * r) ? lo : hi) = mid;
        }
        near(std::sin(lo) * r / std::sqrt(1 - 2 / r), 3 * std::sqrt(3.0), 2e-3, "shadow edge, no spin");
    }

    // With spin: compare every ray of a grid with the analytic potential.
    // Rays within a hair of the edge may differ, so count mismatches.
    for (double a : {0.5, 0.9, 0.998, -0.998}) {
        for (double incl : {10.0, 60.0, 89.0}) {
            int wrong = 0, inside = 0;
            constexpr int n = 60;
            for (int i = 0; i < n; ++i) {
                for (int j = 0; j < n; ++j) {
                    const Ray ray = aim(at(30, incl), a, ((i + 0.5) / n - 0.5) * 0.5, ((j + 0.5) / n - 0.5) * 0.5);
                    const bool want = kerr::captured(30, kerr::angularMomentum(ray.x, ray.p),
                                                     kerr::carter(ray.x, ray.p, a), a);
                    inside += want;
                    wrong += want != falls(ray, a, kStep, 35);
                }
            }
            std::printf("a %+.3f, view %2.0f deg: %d of %d shadow rays, %d mismatched\n", a, incl, inside, n * n, wrong);
            check(inside > 500 && wrong <= 4, "shadow matches the analytic Kerr outline");
        }
    }
}

void deflection() {
    // Weak field: 4/b + 15 pi / (4 b^2).
    const double b = 200, far = 2e5;
    Ray ray{{-far, b, 0}, {1, 0, 0}};
    // Make it null in the curved metric by scaling the momentum.
    for (int i = 0; i < 50; ++i) ray.p *= 1 - kerr::hamiltonian(ray.x, ray.p, 0);
    while (ray.x.x < far) kerr::step(0, kerr::stepSize(kerr::radius(ray.x, 0), 0, 0.02), ray.x, ray.p);
    dvec3 dx, dp;
    kerr::derivative(ray.x, ray.p, 0, dx, dp);
    const double angle = -std::atan2(dx.y, dx.x);
    near(angle, 4 / b + 15 * M_PI / (4 * b * b), 3e-5, "weak-field deflection");
}

void disk() {
    // Page-Thorne flux from its defining integral, with the closed form's scale:
    // flux = -(dOmega/dr) / (E - Omega L)^2 / r * integral (E - Omega L) dL/dr dr.
    for (double a : {0.0, 0.5, 0.9, 0.998}) {
        auto omega = [&](double r) { return 1 / (std::pow(r, 1.5) + a); };
        auto norm = [&](double r) { return std::sqrt(1 - 3 / r + 2 * a * std::pow(r, -1.5)); };
        auto energy = [&](double r) { return (1 - 2 / r + a * std::pow(r, -1.5)) / norm(r); };
        auto momentum = [&](double r) {
            return std::sqrt(r) * (1 - 2 * a * std::pow(r, -1.5) + a * a / (r * r)) / norm(r);
        };
        auto direct = [&](double r) {
            const double r0 = kerr::isco(a);
            double integral = 0;
            constexpr int n = 20000;
            for (int i = 0; i < n; ++i) {
                const double lo = r0 + (r - r0) * i / n, hi = r0 + (r - r0) * (i + 1) / n, mid = (lo + hi) / 2;
                integral += (energy(mid) - omega(mid) * momentum(mid)) * (momentum(hi) - momentum(lo));
            }
            const double slope = (omega(r + 1e-4) - omega(r - 1e-4)) / 2e-4;
            const double e = energy(r) - omega(r) * momentum(r);
            return -slope / (e * e) / r * integral;
        };
        const double base = direct(12) / kerr::diskFlux(12, a);
        for (double r : {8.0, 20.0, 50.0})
            near(direct(r) / kerr::diskFlux(r, a) / base, 1, 1e-3, "disk flux matches its integral");
    }
    check(kerr::diskFlux(5.9, 0) == 0, "no light inside the innermost orbit");
    const auto t = kerr::diskTemperature(0.9, 20, 256);
    // The clock of orbiting gas matches the textbook formula in the disk's plane.
    for (double spin : {0.0, 0.9}) {
        const double r = 7, root = std::pow(r, 1.5), omega = 1 / (root + spin);
        near(kerr::orbitClock({std::sqrt(r * r + spin * spin), 0, 0}, -spin, omega),
             (1 + spin / root) / std::sqrt(1 - 3 / r + 2 * spin / root), 1e-9, "orbiting clock");
    }

    float peak = 0;
    for (float v : t) peak = std::max(peak, v);
    near(peak, 1, 1e-2, "temperature peaks at 1");
}

// Travel time along a ray, added up the way trace.frag does.
double travelTime(dvec3 x, dvec3 p, double a, double toRadius, double stepScale = kStep) {
    const bool inwards = kerr::radius(x, a) > toRadius;
    double time = 0, rate = kerr::clock(x, p, a);
    for (int i = 0; i < 5000; ++i) {
        const double r = kerr::radius(x, a);
        if (inwards ? r <= toRadius : r >= toRadius) break;
        double h = kerr::stepSize(r, a, stepScale);
        // Land on the target; along the axis a radial ray keeps its speed.
        dvec3 dx, dp;
        kerr::derivative(x, p, a, dx, dp);
        h = std::min(h, std::max(1e-6, std::abs(r - toRadius) / length(dx)));
        kerr::step(a, h, x, p);
        const double next = kerr::clock(x, p, a);
        time += 0.5 * h * (rate + next);
        rate = next;
    }
    return time;
}

void delay() {
    // In these coordinates light falling along the axis covers one unit of
    // length in one unit of time, with or without spin.
    near(travelTime({0, 0, 28}, {0, 0, -1}, 0, 3), 25, 1e-3, "falling light, no spin");
    near(travelTime({0, 0, 28}, {0, 0, -1}, -0.9, 3), 25, 1e-3, "falling light, spin 0.9");
    // Climbing out takes longer by the Shapiro delay.
    const double f = 2.0 / 4;
    const double exact = 24 + 4 * std::log(26.0 / 2.0);
    const dvec3 up((1 + f) / (1 - f), 0, 0);
    near(travelTime({4, 0, 0}, up, 0, 28), exact, 0.1, "climbing light, no spin");
    near(travelTime({4, 0, 0}, up, 0, 28, kStep / 16), exact, 1e-3, "climbing light, small steps");
}

}  // namespace

int main(int argc, char** argv) {
    const struct { const char* name; void (*run)(); } tests[] = {
        {"formulas", formulas}, {"conservation", conservation}, {"capture", capture},
        {"deflection", deflection}, {"disk", disk}, {"delay", delay}};
    bool found = false;
    for (const auto& t : tests) {
        if (argc > 1 && std::strcmp(argv[1], t.name)) continue;
        found = true;
        t.run();
    }
    check(found, "known test name");
    return failures;
}
