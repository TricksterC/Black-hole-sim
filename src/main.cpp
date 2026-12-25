#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

#include "camera.h"
#include "renderer.h"
#include "resolution_scaler.h"
#include "settings.h"
#include "ui.h"
#include "window.h"

#ifdef __EMSCRIPTEN__
#include <GLFW/emscripten_glfw3.h>
#include <emscripten.h>
#include <emscripten/html5.h>
#endif

namespace {

struct App {
    GLFWwindow* window = nullptr;
    std::unique_ptr<Renderer> renderer;
    std::unique_ptr<Ui> ui;
    std::optional<ResolutionScaler> scaler;
    OrbitCamera camera;
    Settings settings;

    glm::dvec2 cursor{0};
    bool pressed = false, dragging = false;
    float pinch = 0;        // distance between two fingers, or 0
    bool pinched = false;   // until every finger has lifted
    double last = 0;
    double time = 40;       // simulated, in GM/c^3
    float frameSeconds = 1 / 60.0f;

    void handleMouse(float viewHeight) {
        glm::dvec2 at;
        glfwGetCursorPos(window, &at.x, &at.y);
        const bool down = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
        // A drag belongs to whatever it started on: the panel or the view.
        if (down && !pressed) dragging = !ui->wantsMouse();
        else if (down && dragging && !pinched) camera.drag(at - cursor, viewHeight);
        pressed = down;
        cursor = at;
    }

    void frame() {
        glfwPollEvents();
        const double now = glfwGetTime();
        const float elapsed = float(now - last), dt = std::min(elapsed, 0.1f);
        last = now;
        frameSeconds += 0.05f * (dt - frameSeconds);

        glm::ivec2 size, windowSize;
        glfwGetFramebufferSize(window, &size.x, &size.y);
        glfwGetWindowSize(window, &windowSize.x, &windowSize.y);
        if (size.x <= 0 || size.y <= 0) return;

        handleMouse(float(windowSize.y));
        if (settings.autoOrbit && !dragging) camera.rotate(0.06f * dt);
        camera.update(dt);
        if (!settings.paused) time += double(dt) * settings.speed;

        const float scale = settings.autoResolution ? scaler->update(elapsed) : settings.renderScale;
        renderer->draw(settings, camera, time, size, scale, camera.moving() ? 0.6f : 0.18f);
        ui->draw(settings, camera, 1 / frameSeconds, scale);
#ifndef __EMSCRIPTEN__
        glfwSwapBuffers(window);  // browsers present by themselves
#endif
    }
};

App app;

void onKey(GLFWwindow* window, int key, int, int action, int) {
    if (action != GLFW_PRESS || app.ui->wantsKeyboard()) return;
    if (key == GLFW_KEY_H) app.ui->visible = !app.ui->visible;
    if (key == GLFW_KEY_SPACE) app.settings.paused = !app.settings.paused;
#ifndef __EMSCRIPTEN__
    if (key == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(window, GLFW_TRUE);
#else
    (void)window;
#endif
}

#ifdef __EMSCRIPTEN__
void showError(const char* text) {
    EM_ASM({ Module.showError(UTF8ToString($0)); }, text);
}

// GLFW turns one finger into the mouse; two fingers are handled here.
bool onTouch(int, const EmscriptenTouchEvent* e, void*) {
    if (e->numTouches < 2) {
        app.pinch = 0;
        // On touchend the lifted fingers are still listed, marked as changed.
        if (e->numTouches == 0 || e->touches[0].isChanged) app.pinched = false;
        return false;
    }
    const float distance = std::hypot(float(e->touches[0].clientX - e->touches[1].clientX),
                                      float(e->touches[0].clientY - e->touches[1].clientY));
    if (app.pinch > 0 && distance > 0) app.camera.zoom(app.pinch / distance);
    app.pinch = distance;
    app.pinched = true;
    return false;
}
#endif

struct Options {
    std::string screenshot;
    glm::ivec2 size{1280, 720};
    int benchmark = 0;
};

constexpr const char* kUsage =
    "Usage: black_hole [options]\n"
    "  --size W H                  window or image size\n"
    "  --spin A                    0 to 0.998\n"
    "  --view INCLINATION DISTANCE degrees from the spin axis, GM/c^2\n"
    "  --strict                    physical Doppler contrast, no bloom\n"
    "  --screenshot FILE.ppm       save one image and exit\n"
    "  --benchmark FRAMES          time full-resolution frames and exit\n";

Options parse(int argc, char** argv) {
    Options o;
    int i = 1;
    auto number = [&] {
        if (++i >= argc) throw std::runtime_error(kUsage);
        return float(std::atof(argv[i]));
    };
    for (; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--screenshot" && i + 1 < argc) o.screenshot = argv[++i];
        else if (arg == "--benchmark") o.benchmark = int(number());
        else if (arg == "--size") { o.size.x = std::max(1, int(number())); o.size.y = std::max(1, int(number())); }
        else if (arg == "--view") { const float inclination = number(); app.camera.set(inclination, number()); }
        else if (arg == "--spin") app.settings.spin = std::clamp(number(), 0.0f, 0.998f);
        else if (arg == "--strict") app.settings.setStrict();
        else throw std::runtime_error(kUsage);
    }
    return o;
}

void screenshot(const Options& o) {
    // Average many shifted frames for smooth edges.
    for (int i = 0; i < 32; ++i) app.renderer->draw(app.settings, app.camera, app.time, o.size, 1, 1.0f / (i + 1));
    std::string rgba(size_t(o.size.x) * o.size.y * 4, '\0');
    glReadPixels(0, 0, o.size.x, o.size.y, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    std::ofstream file(o.screenshot, std::ios::binary);
    file << "P6\n" << o.size.x << ' ' << o.size.y << "\n255\n";
    for (int y = o.size.y - 1; y >= 0; --y)
        for (int x = 0; x < o.size.x; ++x) file.write(&rgba[(size_t(y) * o.size.x + x) * 4], 3);
    if (!file) throw std::runtime_error("Could not write " + o.screenshot);
}

void benchmark(const Options& o) {
    glFinish();
    const double start = glfwGetTime();
    for (int i = 0; i < o.benchmark; ++i) {
        app.renderer->draw(app.settings, app.camera, app.time + i, o.size, 1, 0.2f);
        glFinish();
    }
    const double each = (glfwGetTime() - start) / o.benchmark;
    std::printf("%s\n%dx%d: %.2f ms per frame (%.0f fps)\n", reinterpret_cast<const char*>(glGetString(GL_RENDERER)),
                o.size.x, o.size.y, each * 1000, 1 / each);
}

int run(int argc, char** argv) {
    const Options options = parse(argc, argv);
    const bool offscreen = !options.screenshot.empty() || options.benchmark > 0;
    app.window = openWindow(options.size.x, options.size.y, !offscreen);
    if (!app.window) throw std::runtime_error("Could not start 3D graphics (OpenGL ES 3 or WebGL2).");
    app.renderer = std::make_unique<Renderer>();
    app.camera.jump();
    if (offscreen) {
        if (options.benchmark > 0) benchmark(options);
        if (!options.screenshot.empty()) screenshot(options);
        return 0;
    }

    bool touch = false;
#ifdef __EMSCRIPTEN__
    touch = EM_ASM_INT({ return matchMedia('(pointer: coarse)').matches ? 1 : 0; });
    if (touch) app.settings.setQuality(Quality::Medium);
#endif
    // Set before the Ui, which chains its own handlers onto these.
    glfwSetKeyCallback(app.window, onKey);
    glfwSetScrollCallback(app.window, [](GLFWwindow*, double, double y) {
        if (!app.ui->wantsMouse()) app.camera.zoom(std::exp(-0.12f * float(std::clamp(y, -4.0, 4.0))));
    });
    app.ui = std::make_unique<Ui>(app.window, touch);
    // Phones aim for 40 fps and start lower, where a full-size frame is costly.
    app.scaler.emplace(touch ? 0.5f : 0.75f, touch ? 1 / 40.0f : 1 / 60.0f);
    app.last = glfwGetTime();
#ifdef __EMSCRIPTEN__
    emscripten_glfw_make_canvas_resizable(app.window, "window", nullptr);
    emscripten_set_touchstart_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, true, onTouch);
    emscripten_set_touchmove_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, true, onTouch);
    emscripten_set_touchend_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, true, onTouch);
    emscripten_set_touchcancel_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, true, onTouch);
    EM_ASM({ Module.ready(); });
    emscripten_set_main_loop([] {
        try {
            app.frame();
        } catch (const std::exception& e) {
            emscripten_cancel_main_loop();
            showError(e.what());
        }
    }, 0, false);
#else
    while (!glfwWindowShouldClose(app.window)) app.frame();
#endif
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        const int result = run(argc, argv);
#ifndef __EMSCRIPTEN__
        // Free graphics objects while the driver is still loaded.
        app.renderer.reset();
        glfwTerminate();
#endif
        return result;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
#ifdef __EMSCRIPTEN__
        showError(e.what());
#endif
        return 1;
    }
}
