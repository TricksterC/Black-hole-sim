#pragma once
#include <glm/glm.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "camera.h"
#include "fall.h"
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

// A finished picture: rows from the top, four bytes a pixel, opaque.
struct Image {
    glm::ivec2 size{0};
    std::vector<unsigned char> rgba;
};

// A place in the picture the user asked about, and where its light came from.
struct Pick {
    glm::vec2 at{0};          // share of the window from its top left
    glm::dvec2 direction{0};  // tangents from straight ahead
    LightPath path;
    std::string title, detail;
    std::string brief;        // the detail in a few words
    bool aside = false;       // the camera has stepped aside to show the path
    int number = 0;           // tells picks apart
};

// The simulation and its view, without any controls.
class App {
public:
    App(GLFWwindow* window, bool touch);

    // Everything but presenting the image. Returns false when there is nothing
    // new to present, which is while a picture is being taken.
    bool frame(bool pointerOnPanel);

    // Takes a sharp picture of the view, without panels, over the next frames.
    // The scene stands still meanwhile. `done` receives the result.
    void takePicture(glm::ivec2 size, int frames, std::function<void(const Image&)> done);
    // The same shape as the window, with this many pixels on the longer side.
    glm::ivec2 pictureSize(int longerSide) const;
    bool takingPicture() const { return picture_.has_value(); }

    // Named views. With light paths on, they move the eye instead.
    void view(float inclinationDegrees, float distance);
    void setLightPaths(bool on);
    void setEye(float inclinationDegrees, float distance);
    void setFan(bool horizontal);
    // Moves the camera at once, wherever it is; for restoring a saved view.
    void place(float inclinationDegrees, float distance, float azimuthDegrees);
    // Finds out what is at a place in the window, given from its top left. Only
    // while looking through the user's own eyes, not with light paths on.
    void pickAt(glm::vec2 share);
    void showPickedPath();
    void closePick();  // and goes back, if the path was being shown
    const std::optional<Pick>& pick() const { return pick_; }
    // True while light paths are seen from the angle the app chose.
    bool viewIsAutomatic() const;
    void zoom(float factor) { if (!fall_) camera.zoom(factor); }

    // Lets go of the camera, which then falls into the hole. At the end, or when
    // stopped, the view goes back to where it was.
    void startFall();
    void stopFall();
    bool falling() const { return fall_.has_value(); }
    // How the fall is going, once it has begun.
    const std::optional<Fall::Moment>& fallMoment() const { return fallMoment_; }
    // Jumps to this many seconds into a fall from the current view.
    void fallTo(double seconds);
    void setPinching(bool on) { pinching_ = on; }
    // Share of the window that panels cover: left, top, right, bottom.
    void setInsets(glm::vec4 insets);

    // Finishes all easing at once, for screenshots.
    void settle(glm::ivec2 size);
    void draw(glm::ivec2 size, float scale, float fresh, float pixel, bool still = false);

    Settings settings;
    OrbitCamera camera;
    OrbitCamera eye;  // where the light paths end
    Overlay overlay;
    Renderer renderer;
    double time = 40;  // simulated, in GM/c^3

private:
    void handleMouse(float viewHeight, bool pointerOnPanel);
    void frameLightPaths();
    void reframeLightPaths();
    void ease(float seconds);
    void continuePicture();
    void continueFall(float seconds);
    void showFall();
    void endFall();
    void onMouseButton(int button, int action);
    bool fromAbove() const;

    struct Picture {
        glm::ivec2 size;
        int frame = 0, frames;
        GLuint texture = 0, fbo = 0;
        std::function<void(const Image&)> done;
    };
    std::optional<Picture> picture_;

    struct Falling {
        std::optional<Fall> path;  // once the camera has come to rest
        double seconds = 0, startTime = 0;
        glm::vec2 look{0}, lookGoal{0};  // yaw and pitch away from the hole
        bool stopping = false;
    };
    std::optional<Falling> fall_;
    std::optional<Fall::Moment> fallMoment_;

    GLFWwindow* window_;
    float pixel_ = 1;  // framebuffer pixels per window unit
    ResolutionScaler scaler_;
    glm::vec4 insets_{0};
    glm::vec2 shift_{0};
    glm::vec3 framed_{0};  // view that frameLightPaths chose
    glm::vec2 size_{1280, 720};
    std::optional<Pick> pick_;
    glm::vec2 pickedFor_{0};  // spin and disk size when picked
    int picks_ = 0;
    glm::dvec2 pressAt_{0};
    double pressTime_ = 0;
    std::optional<glm::dvec2> click_;
    glm::dvec2 cursor_{0};
    bool pressed_ = false, dragging_ = false, pinching_ = false;
    double last_ = 0, clock_ = 0;
    float frameSeconds_ = 1 / 60.0f;

    std::vector<LightPath> paths_;
    glm::dvec4 pathsFor_{-1};  // what paths_ was traced for
    bool pathsHorizontal_ = false;
};
