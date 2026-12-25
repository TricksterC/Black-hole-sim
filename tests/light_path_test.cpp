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
