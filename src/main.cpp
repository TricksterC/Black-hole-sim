#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <exception>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>

#include "app.h"
#ifdef __EMSCRIPTEN__
#include "web.h"
#else
#include "png.h"
#include "ui.h"
#endif

namespace {

std::unique_ptr<App> app;

struct Options {
    std::string screenshot;
    glm::ivec2 size{1280, 720};
    int benchmark = 0;
    float fall = -1;
};

constexpr const char* kUsage =
    "Usage: black_hole [options]\n"
    "  --size W H                  window or image size\n"
    "  --spin A                    0 to 0.998\n"
    "  --view INCLINATION DISTANCE degrees from the spin axis, GM/c^2\n"
    "  --fall SECONDS              this far into a fall from there, 0 to 35\n"
    "  --strict                    physical Doppler contrast, no bloom\n"
    "  --light-paths               show how light reaches the viewer\n"
    "  --time T                    simulated time to start at, GM/c^3\n"
    "  --screenshot FILE.png       save one image and exit\n"
    "  --benchmark FRAMES          time full-resolution frames and exit\n";

// Reads the command line into options and the app's settings. The app is built
// later, so settings are collected first.
struct Start {
    Options options;
    Settings settings;
    float inclination = 80, distance = 28;
    double time = 40;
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
        else if (arg == "--fall") o.options.fall = number();
        else if (arg == "--strict") o.settings.setStrict();
        else if (arg == "--light-paths") o.settings.lightPaths = true;
        else throw std::runtime_error(kUsage);
    }
    return o;
}

#ifndef __EMSCRIPTEN__
// Saves a picture named after the time, and tells the user where it went.
void savePicture(Ui& ui) {
    if (app->takingPicture()) return;
    app->takePicture(app->pictureSize(3840), 16, [&ui](const Image& image) {
        char name[64];
        const std::time_t now = std::time(nullptr);
        std::strftime(name, sizeof name, "black-hole-%Y%m%d-%H%M%S.png", std::localtime(&now));
        try {
            writePng(name, image);
            ui.notify("Saved " + std::filesystem::absolute(name).string());
        } catch (const std::exception& e) {
            ui.notify(e.what());
        }
    });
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
    app->settle(options.size);
    if (options.fall >= 0) app->fallTo(options.fall);
    if (offscreen) {
        if (options.benchmark > 0) benchmark(options);
        if (!options.screenshot.empty()) {
            app->takePicture(options.size, 32, [&](const Image& image) { writePng(options.screenshot, image); });
            while (app->takingPicture()) app->frame(false);
        }
        return 0;
    }
    // Set before the Ui, which chains its own handlers onto these.
    static Ui* ui = nullptr;
    glfwSetKeyCallback(window, [](GLFWwindow* w, int key, int, int action, int) {
        if (action != GLFW_PRESS || ui->wantsKeyboard()) return;
        if (key == GLFW_KEY_H) ui->visible = !ui->visible;
        if (key == GLFW_KEY_L) app->setLightPaths(!app->settings.lightPaths);
        if (key == GLFW_KEY_S) savePicture(*ui);
        if (key == GLFW_KEY_SPACE) app->settings.paused = !app->settings.paused;
        if (key == GLFW_KEY_F) app->falling() ? app->stopFall() : app->startFall();
        if (key == GLFW_KEY_ESCAPE && app->falling()) app->stopFall();
        else if (key == GLFW_KEY_ESCAPE && app->pick()) app->closePick();
        else if (key == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(w, GLFW_TRUE);
    });
    glfwSetScrollCallback(window, [](GLFWwindow*, double, double y) {
        if (!ui->wantsMouse()) app->zoom(std::exp(-0.12f * float(std::clamp(y, -4.0, 4.0))));
    });
    Ui panel(window);
    ui = &panel;
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        if (!app->frame(ui->wantsMouse())) continue;
        ui->draw(*app);
        if (ui->takeSaveRequest()) savePicture(*ui);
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
