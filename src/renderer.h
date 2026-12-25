#pragma once
#include <glm/glm.hpp>
#include <vector>

#include "camera.h"
#include "gl_util.h"
#include "settings.h"

// Half-float color texture with a framebuffer to draw into it.
struct Target {
    GLuint texture = 0, fbo = 0;
    glm::ivec2 size{0};
    void resize(glm::ivec2 wanted);
};

class Renderer {
public:
    // Needs a current OpenGL ES 3 context that can render to half floats.
    Renderer();

    // Draws to the window. The scene is traced at `scale` times `size`, and
    // blended with earlier frames to smooth edges: `fresh` is the new frame's
    // share, where 1 discards the past.
    void draw(const Settings& s, const OrbitCamera& camera, double time, glm::ivec2 size, float scale, float fresh);

    // Traces into an offscreen image; with shadowOnly, white marks escape.
    void trace(const Settings& s, const OrbitCamera& camera, double time, glm::ivec2 size, bool shadowOnly = false,
               glm::vec2 jitterPixels = glm::vec2(0));
    std::vector<glm::vec4> readTrace() const;

    // Field of view as tangents of the half angles.
    static glm::vec2 tanFov(const Settings& s, glm::ivec2 size);

private:
    void updateDisk(const Settings& s);
    void bloom();

    GLuint vao_ = 0, blackbody_ = 0, disk_ = 0;
    float diskSpin_ = -1, diskOuter_ = -1;  // what disk_ was built for
    Program trace_, copy_, down_, up_, composite_;
    Target scene_, smooth_;
    unsigned frame_ = 0;
    std::vector<Target> bloom_;
};
