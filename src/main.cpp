#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>

#include "app.h"
#ifdef __EMSCRIPTEN__
#include "web.h"
#else
#include "ui.h"
#endif

namespace {

std::unique_ptr<App> app;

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
    "  --light-paths               show how light reaches the viewer\n"
    "  --docking SECONDS           start this far into the docking scene\n"
    "  --no-ship                   leave the ship out\n"
    "  --time T                    simulated time to start at, GM/c^3\n"
    "  --screenshot FILE.ppm       save one image and exit\n"
    "  --benchmark FRAMES          time full-resolution frames and exit\n";

// Reads the command line into options and the app's settings. The app is built
// later, so settings are collected first.
struct Start {
    Options options;
    Settings settings;
    float inclination = 80, distance = 28;
    double time = 40;
    float docking = -1;  // seconds into the docking scene
};

Start parse(int argc, char** argv) {
    Start o;
    int i = 1;
    auto number = [&] {
        if (++i >= argc) throw std::runtime_error(kUsage);
        return float(std::atof(argv[i]));
    };
    for (; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--screenshot" && i + 1 < argc) o.options.screenshot = argv[++i];
        else if (arg == "--benchmark") o.options.benchmark = int(number());
        else if (arg == "--size") {
            o.options.size.x = std::max(1, int(number()));
            o.options.size.y = std::max(1, int(number()));
        }
        else if (arg == "--view") { o.inclination = number(); o.distance = number(); }
        else if (arg == "--spin") o.settings.spin = std::clamp(number(), 0.0f, 0.998f);
        else if (arg == "--time") o.time = number();
        else if (arg == "--strict") o.settings.setStrict();
        else if (arg == "--no-ship") o.settings.ship = false;
        else if (arg == "--docking") o.docking = number();
        else if (arg == "--light-paths") o.settings.lightPaths = true;
        else throw std::runtime_error(kUsage);
    }
    return o;
}

#ifndef __EMSCRIPTEN__
void screenshot(const Options& o) {
    // Average many shifted frames for smooth edges.
    for (int i = 0; i < 32; ++i) app->draw(o.size, 1, 1.0f / (i + 1), 1);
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
        app->time += 1;
        app->draw(o.size, 1, 0.2f, 1);
        glFinish();
    }
    const double each = (glfwGetTime() - start) / o.benchmark;
    std::printf("%s\n%dx%d: %.2f ms per frame (%.0f fps)\n", reinterpret_cast<const char*>(glGetString(GL_RENDERER)),
                o.size.x, o.size.y, each * 1000, 1 / each);
}
#endif

int run(int argc, char** argv) {
    const Start start = parse(argc, argv);
    const Options& options = start.options;
    const bool offscreen = !options.screenshot.empty() || options.benchmark > 0;
    GLFWwindow* window = openWindow(options.size.x, options.size.y, !offscreen);
    if (!window) throw std::runtime_error("Could not start 3D graphics (OpenGL ES 3 or WebGL2).");
#ifdef __EMSCRIPTEN__
    app = std::make_unique<App>(window, webHasTouch());
    webRun(*app, window);
#else
    app = std::make_unique<App>(window, false);
    const bool lightPaths = start.settings.lightPaths;
    app->settings = start.settings;
    app->settings.lightPaths = false;
    app->time = start.time;
    app->camera.set(start.inclination, start.distance);
    app->setLightPaths(lightPaths);
    if (start.docking >= 0) {
        app->playDocking();
        for (float t = 0; t < start.docking; t += 1 / 60.0f) app->advance(1 / 60.0f);
    }
    app->settle(options.size);
    app->renderer.shipMoving = !offscreen;
    if (offscreen) {
        if (options.benchmark > 0) benchmark(options);
        if (!options.screenshot.empty()) screenshot(options);
        return 0;
    }
    // Set before the Ui, which chains its own handlers onto these.
    static Ui* ui = nullptr;
    glfwSetKeyCallback(window, [](GLFWwindow* w, int key, int, int action, int) {
        if (action != GLFW_PRESS || ui->wantsKeyboard()) return;
        if (key == GLFW_KEY_H) ui->visible = !ui->visible;
        if (key == GLFW_KEY_L) app->setLightPaths(!app->settings.lightPaths);
        if (key == GLFW_KEY_D) app->playDocking();
        if (key == GLFW_KEY_SPACE) app->settings.paused = !app->settings.paused;
        if (key == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(w, GLFW_TRUE);
    });
    glfwSetScrollCallback(window, [](GLFWwindow*, double, double y) {
        if (!ui->wantsMouse()) app->zoom(std::exp(-0.12f * float(std::clamp(y, -4.0, 4.0))));
    });
    Ui panel(window);
    ui = &panel;
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        app->frame(ui->wantsMouse());
        ui->draw(*app);
        glfwSwapBuffers(window);
    }
#endif
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        const int result = run(argc, argv);
#ifndef __EMSCRIPTEN__
        // Free graphics objects while the driver is still loaded.
        app.reset();
        glfwTerminate();
#endif
        return result;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
#ifdef __EMSCRIPTEN__
        webShowError(e.what());
#endif
        return 1;
    }
}
