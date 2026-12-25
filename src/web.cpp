#include "web.h"

#include <GLFW/emscripten_glfw3.h>
#include <emscripten.h>
#include <emscripten/html5.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <string_view>

#include "app.h"
#include "kerr.h"

namespace {

App* app = nullptr;

// GLFW turns one finger into the mouse; two fingers are handled here.
bool onTouch(int type, const EmscriptenTouchEvent* e, void*) {
    static float pinch = 0;  // distance between the fingers, or 0
    const bool ending = type == EMSCRIPTEN_EVENT_TOUCHEND || type == EMSCRIPTEN_EVENT_TOUCHCANCEL;
    int down = 0;
    for (int i = 0; i < e->numTouches; ++i) down += !(ending && e->touches[i].isChanged);
    if (down < 2) {
        pinch = 0;
        // Ignore the last finger until it lifts too, or the view would jump.
        if (down == 0 || type == EMSCRIPTEN_EVENT_TOUCHSTART) app->setPinching(false);
        return false;
    }
    const float distance = std::hypot(float(e->touches[0].clientX - e->touches[1].clientX),
                                      float(e->touches[0].clientY - e->touches[1].clientY));
    if (pinch > 0 && distance > 0) app->zoom(pinch / distance);
    pinch = distance;
    app->setPinching(true);
    return false;
}

struct Number {
    std::string_view name;
    float Settings::*member;
};
constexpr Number numbers[] = {
    {"spin", &Settings::spin},           {"cinematic", &Settings::cinematic},
    {"bloom", &Settings::bloom},         {"exposure", &Settings::exposure},
    {"stars", &Settings::starBrightness}, {"diskOuter", &Settings::diskOuter},
    {"diskKelvin", &Settings::diskKelvin}, {"diskBrightness", &Settings::diskBrightness},
    {"diskOpacity", &Settings::diskOpacity}, {"speed", &Settings::speed},
    {"renderScale", &Settings::renderScale}, {"diskThickness", &Settings::diskThickness},
};
struct Switch {
    std::string_view name;
    bool Settings::*member;
};
constexpr Switch switches[] = {
    {"paused", &Settings::paused},
    {"lightDelay", &Settings::lightDelay},
    {"autoOrbit", &Settings::autoOrbit},
    {"autoResolution", &Settings::autoResolution},
};

}  // namespace

bool webHasTouch() {
    return EM_ASM_INT({ return matchMedia('(pointer: coarse)').matches ? 1 : 0; });
}

void webShowError(const char* text) {
    EM_ASM({ Module.showError(UTF8ToString($0)); }, text);
}

void webRun(App& instance, GLFWwindow* window) {
    app = &instance;
    glfwSetScrollCallback(window, [](GLFWwindow*, double, double y) {
        app->zoom(std::exp(-0.12f * float(std::clamp(y, -4.0, 4.0))));
    });
    emscripten_glfw_make_canvas_resizable(window, "window", nullptr);
    emscripten_set_touchstart_callback("#canvas", nullptr, true, onTouch);
    emscripten_set_touchmove_callback("#canvas", nullptr, true, onTouch);
    emscripten_set_touchend_callback("#canvas", nullptr, true, onTouch);
    emscripten_set_touchcancel_callback("#canvas", nullptr, true, onTouch);
    EM_ASM({ Module.ready(); });
    emscripten_set_main_loop([] {
        try {
            glfwPollEvents();
            if (app->frame(false)) EM_ASM({ Module.onFrame(); });
        } catch (const std::exception& e) {
            emscripten_cancel_main_loop();
            webShowError(e.what());
        }
    }, 0, false);
}

// Called from web/ui.js.
extern "C" {

EMSCRIPTEN_KEEPALIVE void bh_set(const char* id, float value) {
    const std::string_view name = id;
    Settings& s = app->settings;
    for (const Number& n : numbers) if (n.name == name) s.*n.member = value;
    for (const Switch& n : switches) if (n.name == name) s.*n.member = value != 0;
    if (name == "quality") s.setQuality(Quality(std::clamp(int(value), 0, 3)));
    if (name == "lightPaths") app->setLightPaths(value != 0);
    if (name == "horizontalFan") app->setFan(value != 0);
    if (name == "eyeAngle") app->setEye(value, app->eye.goalDistance());
    if (name == "eyeDistance") app->setEye(app->eye.goalInclinationDegrees(), value);
    if (name == "time") app->time = value;
}

EMSCRIPTEN_KEEPALIVE float bh_get(const char* id) {
    const std::string_view name = id;
    const Settings& s = app->settings;
    for (const Number& n : numbers) if (n.name == name) return s.*n.member;
    for (const Switch& n : switches) if (n.name == name) return s.*n.member;
    if (name == "quality") return float(int(s.quality));
    if (name == "lightPaths") return s.lightPaths;
    if (name == "horizontalFan") return s.horizontalFan;
    if (name == "eyeAngle") return app->eye.goalInclinationDegrees();
    if (name == "eyeDistance") return app->eye.goalDistance();
    if (name == "eyeTurn") return glm::degrees(app->eye.goalAzimuth());
    if (name == "viewAngle") return app->camera.goalInclinationDegrees();
    if (name == "viewDistance") return app->camera.goalDistance();
    if (name == "viewTurn") return glm::degrees(app->camera.goalAzimuth());
    if (name == "viewIsAutomatic") return app->viewIsAutomatic();
    if (name == "time") return float(std::fmod(app->time, Renderer::kTimeRepeats));
    if (name == "horizon") return float(kerr::horizon(s.spin));
    if (name == "isco") return float(kerr::isco(s.spin));
    return 0;
}

EMSCRIPTEN_KEEPALIVE void bh_look(bool strict) {
    if (strict) app->settings.setStrict();
    else app->settings.setCinematic();
}

EMSCRIPTEN_KEEPALIVE void bh_view(float inclination, float distance) { app->view(inclination, distance); }

EMSCRIPTEN_KEEPALIVE void bh_place(float inclination, float distance, float azimuth) {
    app->place(inclination, distance, azimuth);
}

// Hands the page a picture of the view in raw pixels; see saveImage in ui.js.
EMSCRIPTEN_KEEPALIVE void bh_picture() {
    // Phones get a smaller one: a frame of the full size could stall them.
    app->takePicture(app->pictureSize(webHasTouch() ? 2560 : 3840), 16, [](const Image& image) {
        EM_ASM({ Module.onPicture($0, $1, $2); }, image.rgba.data(), image.size.x, image.size.y);
    });
}

EMSCRIPTEN_KEEPALIVE const char* bh_pick_title() { return app->pick() ? app->pick()->title.c_str() : ""; }
EMSCRIPTEN_KEEPALIVE const char* bh_pick_brief() { return app->pick() ? app->pick()->brief.c_str() : ""; }
EMSCRIPTEN_KEEPALIVE const char* bh_pick_detail() { return app->pick() ? app->pick()->detail.c_str() : ""; }
EMSCRIPTEN_KEEPALIVE void bh_pick_show() { app->showPickedPath(); }
EMSCRIPTEN_KEEPALIVE void bh_pick_close() { app->closePick(); }

EMSCRIPTEN_KEEPALIVE void bh_fall(bool on) { on ? app->startFall() : app->stopFall(); }

EMSCRIPTEN_KEEPALIVE void bh_insets(float left, float top, float right, float bottom) {
    app->setInsets({left, top, right, bottom});
}

// What changes every frame, as numbers: fps, scale, then x, y, visible for the
// eye and for the photon sphere, then the pick: 0 for none, 1 for one in the
// view or 2 with its path shown; its number; x and y. Then the fall: 0 for none,
// 1 for outside the horizon or 2 for inside; radius; time on the falling clock and
// on a distant one.
EMSCRIPTEN_KEEPALIVE const float* bh_overlay() {
    static float out[16];
    const Overlay& o = app->overlay;
    out[0] = o.framesPerSecond;
    out[1] = o.renderScale;
    int i = 2;
    for (const Overlay::Label& label : {o.eye, o.photonSphere}) {
        out[i++] = label.at.x;
        out[i++] = label.at.y;
        out[i++] = label.visible;
    }
    const auto& pick = app->pick();
    out[i++] = !pick ? 0 : pick->aside ? 2 : 1;
    out[i++] = pick ? float(pick->number) : 0;
    out[i++] = pick ? pick->at.x : 0;
    out[i++] = pick ? pick->at.y : 0;
    const auto& fall = app->fallMoment();
    out[i++] = !app->falling() ? 0 : fall && fall->r < kerr::horizon(app->settings.spin) ? 2 : 1;
    out[i++] = fall ? float(fall->r) : app->camera.distance();
    out[i++] = fall ? float(fall->ownTime) : 0;
    out[i++] = fall ? float(fall->farTime) : 0;
    return out;
}

}  // extern "C"
