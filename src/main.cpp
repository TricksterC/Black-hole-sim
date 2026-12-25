#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <fstream>
#include <memory>
#include <string>

#include "camera.h"
#include "renderer.h"
#include "settings.h"
#include "window.h"

#ifdef __EMSCRIPTEN__
#include <GLFW/emscripten_glfw3.h>
#include <emscripten.h>
#endif

namespace {

struct App {
    GLFWwindow* window = nullptr;
    std::unique_ptr<Renderer> renderer;
    OrbitCamera camera;
    Settings settings;
    glm::dvec2 cursor{0};
    double last = 0;
    double time = 40;  // simulated

    void frame() {
        glfwPollEvents();
        const double now = glfwGetTime();
        const float dt = float(std::min(now - last, 0.1));
        last = now;
        glm::ivec2 size, windowSize;
        glfwGetFramebufferSize(window, &size.x, &size.y);
        glfwGetWindowSize(window, &windowSize.x, &windowSize.y);
        glm::dvec2 at;
        glfwGetCursorPos(window, &at.x, &at.y);
        if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT)) camera.drag(at - cursor, float(windowSize.y));
        cursor = at;
        camera.update(dt);
        time += double(dt) * settings.speed;
        if (size.x > 0 && size.y > 0) renderer->draw(settings, camera, time, size, 1);
        glfwSwapBuffers(window);
    }
};

App app;

// --screenshot out.ppm [--size W H] [--view inclination distance] [--spin a] [--strict]
struct Options {
    std::string screenshot;
    glm::ivec2 size{1280, 720};
};

Options parse(int argc, char** argv) {
    Options o;
    auto value = [&](int& i) {
        if (++i >= argc) throw std::runtime_error("Missing value on the command line");
        return argv[i];
    };
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--screenshot") o.screenshot = value(i);
        else if (arg == "--size") { o.size.x = std::atoi(value(i)); o.size.y = std::atoi(value(i)); }
        else if (arg == "--view") {
            const float inclination = float(std::atof(value(i)));
            app.camera.set(inclination, float(std::atof(value(i))));
        }
        else if (arg == "--spin") app.settings.spin = float(std::atof(value(i)));
        else if (arg == "--strict") app.settings.cinematic = app.settings.bloom = app.settings.vignette = 0;
        else throw std::runtime_error("Unknown option " + arg);
    }
    return o;
}

void screenshot(const Options& o) {
    app.renderer->draw(app.settings, app.camera, app.time, o.size, 1);
    std::string rgba(size_t(o.size.x) * o.size.y * 4, '\0');
    glReadPixels(0, 0, o.size.x, o.size.y, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    std::ofstream file(o.screenshot, std::ios::binary);
    file << "P6\n" << o.size.x << ' ' << o.size.y << "\n255\n";
    for (int y = o.size.y - 1; y >= 0; --y)
        for (int x = 0; x < o.size.x; ++x) file.write(&rgba[(size_t(y) * o.size.x + x) * 4], 3);
}

int run(int argc, char** argv) {
    const Options options = parse(argc, argv);
    app.window = openWindow(options.size.x, options.size.y, options.screenshot.empty());
    if (!app.window) return 1;
    app.renderer = std::make_unique<Renderer>();
    app.camera.jump();
    if (!options.screenshot.empty()) {
        screenshot(options);
        return 0;
    }
    glfwSetScrollCallback(app.window, [](GLFWwindow*, double, double y) { app.camera.zoom(std::exp(-0.12f * float(y))); });
    app.last = glfwGetTime();
#ifdef __EMSCRIPTEN__
    emscripten_glfw_make_canvas_resizable(app.window, "window", nullptr);
    emscripten_set_main_loop([] { app.frame(); }, 0, false);
#else
    while (!glfwWindowShouldClose(app.window)) app.frame();
#endif
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        return run(argc, argv);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
}
