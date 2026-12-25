#include "app.h"

#include <algorithm>
#include <cmath>

#include "kerr.h"

// Phones aim for 40 fps and start lower, where a full-size frame is costly.
App::App(GLFWwindow* window, bool touch)
    : window_(window), scaler_(touch ? 0.5f : 0.75f, touch ? 1 / 40.0f : 1 / 60.0f), last_(glfwGetTime()) {
    if (touch) settings.setQuality(Quality::Medium);
}

void App::handleMouse(float viewHeight, bool pointerOnPanel) {
    glm::dvec2 at;
    glfwGetCursorPos(window_, &at.x, &at.y);
    const bool down = glfwGetMouseButton(window_, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
    // A drag belongs to whatever it started on: a panel or the view.
    if (down && !pressed_) dragging_ = !pointerOnPanel;
    else if (down && dragging_ && !pinching_) camera.drag(at - cursor_, viewHeight);
    if (!down) dragging_ = false;
    pressed_ = down;
    cursor_ = at;
}

void App::view(float inclinationDegrees, float distance) {
    if (settings.lightPaths) setEye(inclinationDegrees, distance);
    else camera.set(inclinationDegrees, distance);
}

void App::setLightPaths(bool on) {
    if (on == settings.lightPaths) return;
    settings.lightPaths = on;
    if (on) {
        // Leave the eye where the user was looking from, and step aside.
        eye.set(camera.goalInclinationDegrees(), camera.goalDistance());
        eye.setAzimuth(camera.goalAzimuth());
        eye.jump();
        frameLightPaths();
    } else {
        camera.set(eye.goalInclinationDegrees(), eye.goalDistance());
        camera.setAzimuth(eye.goalAzimuth());
        shift_ = {0, 0};
    }
}

void App::setEye(float inclinationDegrees, float distance) {
    eye.set(inclinationDegrees, distance);
    eye.jump();
    if (settings.lightPaths) frameLightPaths();
}

void App::setFan(bool horizontal) {
    settings.horizontalFan = horizontal;
    if (settings.lightPaths) frameLightPaths();
}

// Looks across the fan, with the eye at the right and the hole to the left.
void App::frameLightPaths() {
    const float inclination = settings.horizontalFan ? 14.0f : 84.0f;
    camera.setAzimuth(eye.goalAzimuth() - 1.5707963f);
    camera.set(inclination, 40);
    OrbitCamera side = camera;
    side.jump();
    const glm::vec2 at(dot(eye.position(), side.right()), dot(eye.position(), side.up()));
    // Fit a box around the hole and the eye into the free part of the window.
    const glm::vec2 low = min(glm::vec2(-10), at - 3.0f), high = max(glm::vec2(10, 9), at + glm::vec2(3, 3));
    const glm::vec2 open = size_ * glm::vec2(1 - insets_.x - insets_.z, 1 - insets_.y - insets_.w);
    const glm::vec2 tangent = std::tan(glm::radians(settings.fovDegrees) / 2) * open / std::max(1.0f, std::min(open.x, open.y));
    const glm::vec2 need = (high - low) * 0.5f / tangent;
    const float distance = std::min(std::max(need.x, need.y), OrbitCamera::kMaxDistance);
    camera.set(inclination, distance);
    shift_ = -(low + high) * 0.5f / (distance * tangent);
    framed_ = {camera.goalAzimuth(), camera.goalInclinationDegrees(), camera.goalDistance()};
}

// After the window or panels change, unless the user has moved the view.
void App::reframeLightPaths() {
    if (viewIsAutomatic()) frameLightPaths();
}

bool App::viewIsAutomatic() const {
    const glm::vec3 now(camera.goalAzimuth(), camera.goalInclinationDegrees(), camera.goalDistance());
    return settings.lightPaths && now == framed_;
}

void App::place(float inclinationDegrees, float distance, float azimuthDegrees) {
    camera.set(inclinationDegrees, distance);
    camera.setAzimuth(glm::radians(azimuthDegrees));
    camera.jump();
}

void App::setInsets(glm::vec4 insets) {
    insets_ = insets;
    reframeLightPaths();
}

void App::ease(float seconds) {
    const float k = 1 - std::exp(-9 * seconds);
    renderer.framing.insets += k * (insets_ - renderer.framing.insets);
    renderer.framing.shift += k * (shift_ - renderer.framing.shift);
    renderer.dim += k * ((settings.lightPaths ? 0.5f : 1.0f) - renderer.dim);
}

void App::settle(glm::ivec2 size) {
    size_ = size;
    if (settings.lightPaths) frameLightPaths();
    camera.jump();
    ease(100);
}

void App::draw(glm::ivec2 size, float scale, float fresh, float pixel) {
    renderer.draw(settings, camera, time, size, scale, fresh);
    overlay.eye.visible = overlay.photonSphere.visible = false;
    if (!settings.lightPaths) return;

    const glm::dvec4 key(eye.position(), settings.spin * 100 + settings.diskOuter);
    if (key != pathsFor_ || pathsHorizontal_ != settings.horizontalFan) {
        pathsFor_ = key;
        pathsHorizontal_ = settings.horizontalFan;
        paths_ = traceLightPaths(eye, settings.spin, settings.diskOuter,
                                 settings.horizontalFan ? Fan::Horizontal : Fan::Vertical);
    }
    const Projection project{camera.position(), camera.right(), camera.up(), camera.forward(),
                             renderer.framing.tangent(settings.fovDegrees, size), renderer.framing.center()};
    const double sphere = kerr::polarPhotonOrbit(settings.spin);
    renderer.drawLines(buildLines(paths_, sphere, project, size, 9 * pixel), float(std::fmod(clock_, 1000.0)), pixel);

    auto label = [&](Overlay::Label& to, glm::dvec3 world) {
        glm::vec2 ndc;
        to.visible = project(world, ndc) && std::max(std::abs(ndc.x), std::abs(ndc.y)) < 1;
        to.at = glm::vec2(0.5f + 0.5f * ndc.x, 0.5f - 0.5f * ndc.y);
    };
    label(overlay.eye, eye.position());
    label(overlay.photonSphere, -sphere * camera.up());
}

glm::ivec2 App::pictureSize(int longerSide) const {
    GLint limit = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &limit);
    const float scale = float(std::min(longerSide, limit)) / std::max(size_.x, size_.y);
    return max(glm::ivec2(round(size_ * scale)), glm::ivec2(1));
}

void App::takePicture(glm::ivec2 size, int frames, std::function<void(const Image&)> done) {
    if (picture_) return;
    Picture p{.size = size, .frames = frames, .done = std::move(done)};
    glGenTextures(1, &p.texture);
    glBindTexture(GL_TEXTURE_2D, p.texture);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, size.x, size.y);
    glGenFramebuffers(1, &p.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, p.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, p.texture, 0);
    picture_ = std::move(p);
}

// Draws one of the slightly shifted frames that average to a smooth picture.
void App::continuePicture() {
    Picture& p = *picture_;
    const Framing onScreen = renderer.framing;
    renderer.framing.insets = glm::vec4(0);
    renderer.output = p.fbo;
    renderer.starSize = float(p.size.x) / size_.x;
    draw(p.size, 1, 1.0f / float(p.frame + 1), pixel_ * renderer.starSize);
    renderer.starSize = 1;
    renderer.output = 0;
    renderer.framing = onScreen;
    if (++p.frame < p.frames) return;

    Image image{p.size, std::vector<unsigned char>(size_t(p.size.x) * p.size.y * 4)};
    glBindFramebuffer(GL_FRAMEBUFFER, p.fbo);
    glReadPixels(0, 0, p.size.x, p.size.y, GL_RGBA, GL_UNSIGNED_BYTE, image.rgba.data());
    glDeleteFramebuffers(1, &p.fbo);
    glDeleteTextures(1, &p.texture);
    // OpenGL starts at the bottom row; pictures start at the top.
    const size_t row = size_t(p.size.x) * 4;
    for (int y = 0; y < p.size.y / 2; ++y)
        std::swap_ranges(&image.rgba[y * row], &image.rgba[y * row] + row, &image.rgba[(p.size.y - 1 - y) * row]);
    for (size_t i = 3; i < image.rgba.size(); i += 4) image.rgba[i] = 255;
    const auto done = std::move(p.done);
    picture_.reset();
    done(image);
}

bool App::frame(bool pointerOnPanel) {
    if (picture_) {
        continuePicture();
        last_ = glfwGetTime();
        return false;
    }
    const double now = glfwGetTime();
    const float elapsed = float(now - last_), dt = std::min(elapsed, 0.1f);
    last_ = now;
    clock_ += dt;
    frameSeconds_ += 0.05f * (dt - frameSeconds_);

    glm::ivec2 size, windowSize;
    glfwGetFramebufferSize(window_, &size.x, &size.y);
    glfwGetWindowSize(window_, &windowSize.x, &windowSize.y);
    if (size.x <= 0 || size.y <= 0) return false;
    pixel_ = float(size.y) / float(windowSize.y);
    if (glm::vec2(size) != size_) {
        size_ = size;
        reframeLightPaths();
    }

    handleMouse(float(windowSize.y), pointerOnPanel);
    if (settings.autoOrbit && !dragging_) camera.rotate(0.06f * dt);
    camera.update(dt);
    if (!settings.paused) time += double(dt) * settings.speed;

    const bool easing = length(insets_ - renderer.framing.insets) + length(shift_ - renderer.framing.shift) > 1e-3f;
    ease(dt);
    const float scale = settings.autoResolution ? scaler_.update(elapsed) : settings.renderScale;
    draw(size, scale, camera.moving() || easing ? 0.6f : 0.18f, pixel_);
    overlay.framesPerSecond = 1 / frameSeconds_;
    overlay.renderScale = scale;
    return true;
}
