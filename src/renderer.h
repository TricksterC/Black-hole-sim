#pragma once
#include <glm/glm.hpp>
#include <optional>
#include <vector>

#include "camera.h"
#include "fall.h"
#include "gl_util.h"
#include "light_paths.h"
#include "settings.h"

// Half-float color texture with a framebuffer to draw into it.
struct Target {
    GLuint texture = 0, fbo = 0;
    glm::ivec2 size{0};
    void resize(glm::ivec2 wanted);
};

// Places the hole inside part of the window, so panels do not cover it.
struct Framing {
    glm::vec4 insets{0};  // covered share of the window: left, top, right, bottom
    glm::vec2 shift{0};   // of the hole within the free area, from -1 to 1

    // Tangents of the half angles of view, and the hole's place on screen.
    glm::vec2 tangent(float fovDegrees, glm::vec2 size) const;
    glm::vec2 center() const;
};

// A viewer in free fall, in the coordinates of Fall.
struct Faller {
    glm::dvec3 position;
    kerr::Frame frame;
    double startRadius, shiftAtRest;  // where the fall began
    float fovDegrees, exposure = 1;
};

class Renderer {
public:
    // Needs a current OpenGL ES 3 context that can render to half floats.
    Renderer();

    // Draws to the window. The scene is traced at `scale` times `size`, and
    // blended with earlier frames to smooth edges: `fresh` is the new frame's
    // share, where 1 discards the past. When the view is `still`, a small
    // `scale` loses little detail, since it is gathered over several frames.
    void draw(const Settings& s, const OrbitCamera& camera, double time, glm::ivec2 size, float scale, float fresh,
              bool still = false);

    // Where draw() puts the finished image: 0 is the window.
    GLuint output = 0;

    enum class Trace { Picture, Shadow, Source };
    // Where most of a pixel's light comes from.
    struct Source {
        enum Kind { Disk, Sky, Hole, Ship } kind;
        float along;  // for the disk and the ship: how far along the ray, in its parameter s
    };

    // What the picture shows at a place, given as a share from the bottom left.
    Source sourceAt(const Settings& s, const OrbitCamera& camera, double time, glm::ivec2 size, glm::vec2 uv);

    // Traces into an offscreen image.
    void trace(const Settings& s, const OrbitCamera& camera, double time, glm::ivec2 size, Trace mode = Trace::Picture,
               glm::vec2 jitter = glm::vec2(0), glm::ivec2 viewSize = glm::ivec2(0));
    std::vector<glm::vec4> readTrace() const;

    // Adds light-path lines on top of the window.
    void drawLines(const std::vector<LineVertex>& vertices, float clock, float pixel);

    // Simulated time after which the gas pattern starts over.
    static constexpr double kTimeRepeats = 64 * 90.0;

    Framing framing;
    float starSize = 1;  // in pixels, for pictures sharper than the window
    float dim = 1;  // scene brightness behind the light paths
    float fade = 1;  // of the whole picture, to black
    std::optional<Faller> faller;  // if set, whose eyes to look through instead of the camera

private:
    void loadSky();
    void makeNoise();
    void updateDisk(const Settings& s);
    void bloom();

    GLuint vao_ = 0, blackbody_ = 0, disk_ = 0;
    GLuint starCells_ = 0, stars_ = 0, milkyWay_ = 0, noise_ = 0;
    float diskSpin_ = -1, diskOuter_ = -1;  // what disk_ was built for
    GLuint lineVao_ = 0, lineBuffer_ = 0;
    Program trace_, gather_, down_, up_, composite_, lines_;
    Target scene_, smooth_, single_;
    unsigned frame_ = 0;
    std::vector<Target> bloom_;
};
