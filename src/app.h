#pragma once
#include <glm/glm.hpp>

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "camera.h"
#include "light_paths.h"
#include "renderer.h"
#include "resolution_scaler.h"
#include "settings.h"
#include "window.h"

// Labels and readings that the controls draw over the view.
struct Overlay {
    struct Label {
        glm::vec2 at{0};  // share of the window from its top left
        bool visible = false;
    };
    Label eye, photonSphere;
    float framesPerSecond = 0, renderScale = 1;
};

// The simulation and its view, without any controls.
class App {
public:
    App(GLFWwindow* window, bool touch);

    void frame(bool pointerOnPanel);  // everything but presenting the image

    // Named views. With light paths on, they move the eye instead.
    void view(float inclinationDegrees, float distance);
    void setLightPaths(bool on);
    void setEye(float inclinationDegrees, float distance);
    void setFan(bool horizontal);
    // Follows the ship while it acts out a docking; again to leave early.
    void playDocking();
    void stopDocking();
    void zoom(float factor) { camera.zoom(factor); }
    void setPinching(bool on) { pinching_ = on; }
    // Share of the window that panels cover: left, top, right, bottom.
    void setInsets(glm::vec4 insets);

    // Finishes all easing at once, for screenshots.
    void settle(glm::ivec2 size);
    void draw(glm::ivec2 size, float scale, float fresh, float pixel);

    Settings settings;
    OrbitCamera camera;
    OrbitCamera eye;  // where the light paths end
    Overlay overlay;
    Renderer renderer;
    ShipScene ship;
    double time = 40;  // simulated, in GM/c^3

    void advance(float seconds);  // moves the simulation, not the view's easing

private:
    void handleMouse(float viewHeight, bool pointerOnPanel);
    void frameLightPaths();
    void reframeLightPaths();
    void ease(float seconds);

    GLFWwindow* window_;
    ResolutionScaler scaler_;
    glm::vec4 insets_{0};
    glm::vec2 shift_{0};
    glm::vec2 viewBefore_{80, 28};  // to return to after the docking
    glm::vec3 framed_{0};  // view that frameLightPaths chose
    glm::vec2 size_{1280, 720};
    glm::dvec2 cursor_{0};
    bool pressed_ = false, dragging_ = false, pinching_ = false;
    double last_ = 0, clock_ = 0;
    float frameSeconds_ = 1 / 60.0f;

    std::vector<LightPath> paths_;
    glm::dvec4 pathsFor_{-1};  // what paths_ was traced for
    bool pathsHorizontal_ = false;
};
