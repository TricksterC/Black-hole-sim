#include "fall.h"

#include <algorithm>
#include <cmath>

Fall::Fall(glm::dvec3 from, double spin) : spin_(spin) {
    const double r = kerr::radius(from, spin), turn = 2 * kerr::turn(r, spin);
    const double c = std::cos(turn), s = std::sin(turn);
    const glm::dvec3 x(c * from.x - s * from.y, s * from.x + c * from.y, from.z);
    const glm::dvec4 p = kerr::lower(x, kerr::atRest(x, spin), spin);
    energy_ = -p.w;
    points_.push_back({x, glm::dvec3(p) / energy_, r, 0, 0, 0});
    const double end = std::max(kerr::innerHorizon(spin) + 0.03, 0.3);
    while (points_.back().r > end) points_.push_back(after(points_.back(), 0.005 * points_.back().r));

    // The straight line inwards differs a little between the two coordinates.
    // Find where the viewer at rest was looking, by moving it a hair that way.
    const double hair = 1e-5;
    const glm::dvec3 ahead = -normalize(from), to = from + hair * ahead;
    const double nearer = kerr::radius(to, spin), turned = 2 * kerr::turn(nearer, spin);
    const double c1 = std::cos(turned), s1 = std::sin(turned);
    const glm::dvec4 look = glm::dvec4(c1 * to.x - s1 * to.y - x.x, s1 * to.x + c1 * to.y - x.y, to.z - x.z,
                                       2 * (kerr::lag(nearer, spin) - kerr::lag(r, spin)));
    const kerr::Frame f = frame(at(0), 0, 0);
    aim_ = std::atan2(dot(f.right, look), dot(f.forward, look));
}

Fall::Point Fall::after(Point q, double h) const {
    const double before = kerr::clock(q.x, q.p, spin_);
    const glm::dvec3 x = q.x, p = q.p;
    kerr::step(spin_, h / 2, q.x, q.p);
    const double middle = kerr::clock(q.x, q.p, spin_);
    q.x = x;
    q.p = p;
    kerr::step(spin_, h, q.x, q.p);
    q.time += h / 6 * (before + 4 * middle + kerr::clock(q.x, q.p, spin_));
    q.s += h;
    q.r = kerr::radius(q.x, spin_);
    // Light from straight behind covers one unit of length in one of time. With
    // spin that misses the viewer by a hair near the end, so never turn back.
    q.farTime = std::max(q.farTime, q.time + q.r - startRadius());
    return q;
}

Fall::Moment Fall::atRadius(double r) const {
    // The last point still further out, then the rest of the way from there.
    const auto next = std::partition_point(points_.begin() + 1, points_.end() - 1, [&](const Point& q) { return q.r > r; });
    const Point& before = *(next - 1);
    double lo = 0, hi = next->s - before.s;
    for (int i = 0; i < 40; ++i) {
        const double h = (lo + hi) / 2;
        (after(before, h).r > r ? lo : hi) = h;
    }
    const Point q = after(before, hi);
    glm::dvec3 dx, dp;
    kerr::derivative(q.x, q.p, spin_, dx, dp);
    return {.x = q.x,
            .u = energy_ * glm::dvec4(dx, kerr::clock(q.x, q.p, spin_)),
            .r = q.r,
            .ownTime = q.s / energy_,
            .time = q.time,
            .farTime = q.farTime};
}

Fall::Moment Fall::at(double seconds) const {
    // log(r) follows a smooth curve through the start, the horizon and the end.
    const double top = std::log(startRadius()), edge = std::log(kerr::horizon(spin_)), bottom = std::log(points_.back().r);
    const double before = (edge - top) / kHorizonAt, after = (bottom - edge) / (kSeconds - kHorizonAt);
    const double slope = 2 * before * after / (before + after);
    const auto curve = [](double t, double length, double a, double b, double slopeA, double slopeB) {
        const double u = t / length, v = 1 - u;
        return v * v * ((1 + 2 * u) * a + u * length * slopeA) + u * u * ((1 + 2 * v) * b - v * length * slopeB);
    };
    const double t = std::clamp(seconds, 0.0, kSeconds);
    return atRadius(std::exp(t < kHorizonAt ? curve(t, kHorizonAt, top, edge, 0, slope)
                                            : curve(t - kHorizonAt, kSeconds - kHorizonAt, edge, bottom, slope, after)));
}

kerr::Frame Fall::frame(const Moment& m, double yaw, double pitch) const {
    const glm::dvec3 ahead = -normalize(m.x), right = normalize(cross(ahead, glm::dvec3(0, 0, 1)));
    const kerr::Frame f = kerr::movingFrame(m.x, m.u, right, cross(right, ahead), ahead, spin_);
    yaw += aim_ * (m.r - kerr::horizon(spin_)) / (startRadius() - kerr::horizon(spin_));
    const glm::dvec4 level = std::cos(yaw) * f.forward + std::sin(yaw) * f.right;
    return {.observer = f.observer,
            .right = std::cos(yaw) * f.right - std::sin(yaw) * f.forward,
            .up = std::cos(pitch) * f.up - std::sin(pitch) * level,
            .forward = std::cos(pitch) * level + std::sin(pitch) * f.up};
}
