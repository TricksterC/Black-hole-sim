// Compares the shadow the GPU draws with the exact Kerr shadow, pixel by pixel.
// Usage: render_test [spin [max steps [step scale]]]. Exits with 77 (skipped) when no graphics context is available.
#include "kerr.h"
#include "renderer.h"
#include "window.h"

#include <cstdlib>

#include "check.h"

int main(int argc, char** argv) {
    if (!openWindow(64, 64, false)) return 77;
    Renderer renderer;
    const glm::ivec2 size(400, 400);
    const float spin = argc > 1 ? float(std::atof(argv[1])) : 0.9f;
    {
        for (float inclination : {10.0f, 60.0f, 89.0f}) {
            Settings s;
            s.spin = spin;
            if (argc > 2) s.maxSteps = std::atoi(argv[2]);
            if (argc > 3) s.stepScale = float(std::atof(argv[3]));
            OrbitCamera camera;
            camera.set(inclination, 25);
            camera.jump();
            renderer.trace(s, camera, 0, size, Renderer::Trace::Shadow);
            const auto pixels = renderer.readTrace();

            const double a = -double(spin);
            const glm::dvec3 x = camera.position();
            const kerr::Frame f = kerr::staticFrame(x, camera.right(), camera.up(), camera.forward(), a);
            const glm::dvec2 tangent = Framing{}.tangent(s.fovDegrees, size);
            const double r0 = kerr::radius(x, a);
            int inside = 0, wrong = 0;
            for (int j = 0; j < size.y; ++j) {
                for (int i = 0; i < size.x; ++i) {
                    const glm::dvec2 uv = (glm::dvec2(i, j) + 0.5) / glm::dvec2(size) * 2.0 - 1.0;
                    const glm::dvec3 d = normalize(glm::dvec3(uv * tangent, 1));
                    const glm::dvec4 q = f.observer + d.x * f.right + d.y * f.up + d.z * f.forward;
                    const glm::dvec3 p = glm::dvec3(q) / -q.w;
                    const bool dark = kerr::captured(r0, kerr::angularMomentum(x, p), kerr::carter(x, p, a), a);
                    inside += dark;
                    wrong += dark != (pixels[size_t(j) * size.x + i].x < 0.5f);
                }
            }
            std::printf("spin %.3f, view %2.0f deg: shadow %d px, %d px differ\n", spin, inclination, inside, wrong);
            // The outline is about 700 px long; allow a few to round differently.
            check(inside > 10000 && wrong <= 20, "rendered shadow matches the exact outline");
        }
    }
    check(glGetError() == GL_NO_ERROR, "no OpenGL errors");
    return failures;
}
