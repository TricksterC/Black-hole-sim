#include "light_paths.h"

#include "check.h"
#include "kerr.h"

int main() {
    int counts[3] = {};
    for (double spin : {0.0, 0.9, 0.998}) {
        for (Fan fan : {Fan::Vertical, Fan::Horizontal}) {
            OrbitCamera eye;
            eye.set(80, 28);
            eye.jump();
            for (const LightPath& path : traceLightPaths(eye, spin, 20, fan)) {
                ++counts[int(path.end)];
                const glm::dvec3 last = path.points.back();
                const double r = kerr::radius(last, spin);
                near(length(path.points.front() - eye.position()), 0, 1e-9, "paths start at the eye");
                check(path.points.size() >= 3, "paths have a course");
                if (path.end == PathEnd::Disk) {
                    near(last.z, 0, 1e-9, "disk light starts on the disk");
                    check(r >= kerr::isco(spin) && r <= 20, "and between its edges");
                }
                if (path.end == PathEnd::Sky) check(r > 60, "sky light comes from far away");
                if (path.end == PathEnd::Hole) check(r < 4, "dark directions end at the hole");
            }
        }
    }
    check(counts[0] > 10 && counts[1] > 10 && counts[2] > 5, "every kind of path appears");

    // Far from the hole light turns by about 4 GM/c^2 over the distance.
    OrbitCamera distant;
    distant.set(80, 100);
    distant.jump();
    const LightPath wide = tracePath(distant, 0, 20, {0.4, 0}, 0);
    check(wide.end == PathEnd::Sky, "a wide ray reaches the sky");
    check(wide.turned > 0.06 && wide.turned < 0.16, "and turns a little");
    near(wide.nearest, 100 * std::sin(std::atan(0.4)), 3, "passing about where it was aimed");

    // Without spin the shift of light sent straight up from the disk is known.
    OrbitCamera above;
    above.set(1.2f, 100);
    above.jump();
    const LightPath up = tracePath(above, 0, 20, {0, 0.1}, 0);
    check(up.end == PathEnd::Disk, "seen from above, the disk is there");
    const double r = length(up.points.back());
    near(up.shift, std::sqrt((1 - 3 / r) / (1 - 2.0 / 100)), 0.01, "gravity and time dilation redden it");

    // Letting a ray through the disk makes it go on.
    OrbitCamera eye;
    eye.set(80, 28);
    eye.jump();
    const LightPath first = tracePath(eye, 0.9, 20, {0, 0.25}, 0), through = tracePath(eye, 0.9, 20, {0, 0.25}, -1);
    check(first.end == PathEnd::Disk && through.end != PathEnd::Disk, "the disk can be ignored");
    check(through.points.size() > first.points.size(), "and the ray goes on behind it");
    LightPath cut = through;
    endNear(cut, through.points[4]);
    near(length(cut.points.back() - through.points[4]), 0, 1e-9, "paths can be cut short");

    // Projection: the hole's center lands where the framing puts it.
    OrbitCamera camera;
    camera.jump();
    const Projection view{camera.position(), camera.right(), camera.up(), camera.forward(), {1, 1}, {0.25, -0.5}};
    glm::vec2 at;
    check(view({0, 0, 0}, at), "the hole is in front");
    near(at.x, 0.25, 1e-6, "horizontal center");
    near(at.y, -0.5, 1e-6, "vertical center");
    check(!view(camera.position() * 1.1, at), "points behind the camera are rejected");
    return failures;
}
