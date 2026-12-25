// Checks that what the GPU says fills a pixel agrees with the path the CPU
// traces for it. Exits with 77 (skipped) without a graphics context.
#include "check.h"
#include "kerr.h"
#include "light_paths.h"
#include "renderer.h"
#include "window.h"

int main() {
    if (!openWindow(64, 64, false)) return 77;
    Renderer renderer;
    renderer.framing.insets = {0.25f, 0, 0, 0.1f};  // as with a sidebar open
    Settings s;
    OrbitCamera camera;
    camera.set(80, 28);
    camera.jump();
    const glm::ivec2 size(1280, 720);
    for (float thickness : {0.0f, 0.07f, 0.2f}) {
        s.diskThickness = thickness;
        int counts[4] = {}, wrong = 0;
        for (int j = 0; j < 24; ++j) {
            for (int i = 0; i < 40; ++i) {
                const glm::vec2 uv((i + 0.5f) / 40, (j + 0.5f) / 24);
                const Renderer::Source source = renderer.sourceAt(s, camera, 40, size, uv);
                const glm::dvec2 direction =
                    (uv * 2.0f - 1.0f - renderer.framing.center()) * renderer.framing.tangent(s.fovDegrees, size);
                ++counts[source.kind];
                if (source.kind == Renderer::Source::Ship) continue;
                if (source.kind != Renderer::Source::Disk) {
                    const LightPath path = tracePath(camera, s.spin, direction);
                    wrong += path.end != (source.kind == Renderer::Source::Sky ? PathEnd::Sky : PathEnd::Hole);
                    continue;
                }
                // The path has to end inside the gas.
                const glm::dvec3 end = tracePath(camera, s.spin, direction, source.along).points.back();
                const double r = kerr::radius(end, s.spin);
                wrong += r < kerr::isco(s.spin) - 0.1 || r > s.diskOuter + 0.1 || std::abs(end.z) > thickness * r + 0.1;
            }
        }
        std::printf("thickness %.2f: disk %d, sky %d, hole %d, ship %d; %d disagree\n", thickness, counts[0], counts[1],
                    counts[2], counts[3], wrong);
        check(counts[0] > 100 && counts[1] > 100 && counts[2] > 20, "all kinds of pixel appear");
        check(wrong <= 5, "GPU and CPU agree on where light comes from");
    }
    check(glGetError() == GL_NO_ERROR, "no OpenGL errors");
    return failures;
}
