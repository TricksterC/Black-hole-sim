#include "light_paths.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "kerr.h"

namespace {

constexpr double kFar = 75;  // where sky paths are cut off

LightPath trace(glm::dvec3 x, glm::dvec3 p, double spin, double diskOuter) {
    // Backward light around spin +a is forward light around spin -a.
    const double a = -spin, horizon = kerr::horizon(a), inner = kerr::isco(spin);
    LightPath path{PathEnd::Hole, {x}};
    const double far = std::max(kFar, 1.5 * length(x));
    for (int i = 0; i < 1500; ++i) {
        const glm::dvec3 before = x;
        kerr::step(a, kerr::stepSize(kerr::radius(x, a), a, 0.04), x, p);
        if ((before.z > 0) != (x.z > 0)) {
            const glm::dvec3 hit = mix(before, x, before.z / (before.z - x.z));
            const double r = kerr::radius(hit, a);
            if (r > inner && r < diskOuter) {
                path.points.push_back(hit);
                path.end = PathEnd::Disk;
                return path;
            }
        }
        path.points.push_back(x);
        const double r = kerr::radius(x, a);
        if (r < horizon) return path;
        if (r > far && dot(x, p) > 0) {
            path.end = PathEnd::Sky;
            return path;
        }
    }
    return path;  // circling the hole for good: effectively dark
}

}  // namespace

std::vector<LightPath> traceLightPaths(const OrbitCamera& eye, double spin, double diskOuter, Fan fan) {
    // Aim by closest approach in flat space, denser near the shadow's edge.
    constexpr double aims[] = {1.2, 3.0, 4.4, 5.0, 5.4, 5.9, 6.8, 8.2, 10.5, 14.0, 19.0};
    const glm::dvec3 x = eye.position();
    const kerr::Frame f = kerr::staticFrame(x, eye.right(), eye.up(), eye.forward(), -spin);
    std::vector<LightPath> paths;
    for (double sign : {1.0, -1.0}) {
        for (double aim : aims) {
            const double angle = sign * std::atan(aim / length(x));
            const double side = std::sin(angle), ahead = std::cos(angle);
            const glm::dvec4 p = f.observer + side * (fan == Fan::Vertical ? f.up : f.right) + ahead * f.forward;
            paths.push_back(trace(x, glm::dvec3(p) / -p.w, spin, diskOuter));
        }
    }
    return paths;
}

bool Projection::operator()(glm::dvec3 world, glm::vec2& ndc) const {
    const glm::dvec3 v = world - position;
    const double depth = dot(v, forward);
    if (depth < 0.2) return false;
    ndc = glm::vec2(glm::dvec2(dot(v, right), dot(v, up)) / (depth * tangent) + center);
    return true;
}

std::vector<LineVertex> buildLines(const std::vector<LightPath>& paths, double photonSphere,
                                   const Projection& projection, glm::vec2 pixels, float halfWidth) {
    std::vector<LineVertex> out;
    struct Joint { glm::vec2 at; float along; };
    std::vector<Joint> run;

    // Draws the collected joints as one mitred strip, so nothing overlaps.
    auto flush = [&](float kind, float seed) {
        const glm::vec2 toPixels = pixels * 0.5f;
        std::vector<LineVertex> edge;
        for (size_t i = 0; i < run.size(); ++i) {
            const glm::vec2 here = run[i].at * toPixels;
            auto direction = [&](size_t a, size_t b) { return normalize((run[b].at - run[a].at) * toPixels); };
            const glm::vec2 in = i > 0 ? direction(i - 1, i) : direction(i, i + 1);
            const glm::vec2 next = i + 1 < run.size() ? direction(i, i + 1) : in;
            const glm::vec2 sum = in + next;
            const glm::vec2 t = length(sum) > 1e-3f ? normalize(sum) : in;
            const float stretch = std::min(2.0f, 1 / std::max(0.3f, dot(t, in)));
            const glm::vec2 offset = glm::vec2(-t.y, t.x) * halfWidth * stretch;
            for (float side : {-1.0f, 1.0f})
                edge.push_back({(here + side * offset) / toPixels, {side * halfWidth, 0}, run[i].along, kind, seed});
        }
        for (size_t i = 0; i + 3 < edge.size(); i += 2)
            for (size_t k : {0, 1, 2, 2, 1, 3}) out.push_back(edge[i + k]);
        run.clear();
    };
    auto add = [&](glm::dvec3 world, float along) {
        glm::vec2 ndc;
        // Lines that leave the view by a wide margin only cost time.
        if (!projection(world, ndc) || std::max(std::abs(ndc.x), std::abs(ndc.y)) > 20) return false;
        // Drop joints closer than a pixel: they have no clear direction.
        if (run.empty() || length((ndc - run.back().at) * pixels) > 2) run.push_back({ndc, along});
        return true;
    };
    auto finish = [&](float kind, float seed) {
        if (run.size() > 1) flush(kind, seed);
        run.clear();
    };

    for (size_t n = 0; n < paths.size(); ++n) {
        const LightPath& path = paths[n];
        const float kind = float(path.end), seed = float(n) * 0.382f;
        double along = 0;
        for (size_t i = 0; i < path.points.size(); ++i) {
            if (i) along += length(path.points[i] - path.points[i - 1]);
            if (!add(path.points[i], float(along))) finish(kind, seed);
        }
        finish(kind, seed);
        glm::vec2 at;
        if (path.end == PathEnd::Disk && projection(path.points.back(), at)) {
            // Smaller when seen from afar, so neighbors stay apart.
            const double depth = dot(path.points.back() - projection.position, projection.forward);
            const float size = std::min(2.2f * halfWidth, float(0.45 * pixels.y / (depth * projection.tangent.y)));
            const glm::vec2 corner[] = {{-1, -1}, {1, -1}, {-1, 1}, {-1, 1}, {1, -1}, {1, 1}};
            for (glm::vec2 c : corner)
                out.push_back({at + c * size / (pixels * 0.5f), c, float(along), LineVertex::kDot, seed});
        }
    }

    constexpr int segments = 96;
    for (int i = 0; i <= segments; ++i) {
        const double t = 2 * std::numbers::pi * i / segments;
        add(photonSphere * (std::cos(t) * projection.right + std::sin(t) * projection.up), float(i) / segments);
    }
    finish(LineVertex::kRing, 0);
    return out;
}
