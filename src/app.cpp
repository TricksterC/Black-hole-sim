#include "app.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "kerr.h"

// Computers aim for 45 to 60 fps. Phones aim for 40 and start lower, where a
// full-size frame is costly.
App::App(GLFWwindow* window, bool touch)
    : window_(window), scaler_(touch ? 0.5f : 0.75f, touch ? 1 / 40.0f : 1 / 52.0f), last_(glfwGetTime()) {
    if (touch) settings.setQuality(Quality::Medium);
    // A callback, since a quick tap can start and end within one frame.
    glfwSetWindowUserPointer(window, this);
    glfwSetMouseButtonCallback(window, [](GLFWwindow* w, int button, int action, int) {
        static_cast<App*>(glfwGetWindowUserPointer(w))->onMouseButton(button, action);
    });
}

void App::onMouseButton(int button, int action) {
    if (button != GLFW_MOUSE_BUTTON_LEFT) return;
    glm::dvec2 at;
    glfwGetCursorPos(window_, &at.x, &at.y);
    if (action == GLFW_PRESS) {
        pressAt_ = at;
        pressTime_ = glfwGetTime();
    } else if (length(at - pressAt_) < 5 && glfwGetTime() - pressTime_ < 0.5 && !pinching_) {
        click_ = at;
    }
}

namespace {

std::string format(const char* pattern, double value) {
    char text[160];
    std::snprintf(text, sizeof text, pattern, value);
    return text;
}

// Says in words where the light of a picked place came from.
void describe(Pick& pick, Renderer::Source source, bool eyeAbove, double spin) {
    const LightPath& path = pick.path;
    const double degrees = glm::degrees(path.turned);
    const std::string turned = degrees < 3 ? "came almost straight to you" : format("turned %.0f\u00b0 on its way", degrees);
    if (source.kind == Renderer::Source::Ship) {
        pick.title = "A small ship";
        pick.detail = "Someone else is out here.";
    } else if (path.end == PathEnd::Disk) {
        const glm::dvec3 before = path.points[path.points.size() - 2], hit = path.points.back();
        pick.title = "Light from the disk";
        pick.detail = format("It left the gas %.1f GM/c\u00b2 from the center", kerr::radius(hit, spin)) +
                      ((before.z > hit.z) == eyeAbove ? ", on the side facing you, and " : ", on the side facing away from you, and ") +
                      turned + ". ";
        const double percent = std::round(100 * (path.shift - 1));
        pick.brief = percent > 0   ? format("%.0f%% bluer", percent)
                     : percent < 0 ? format("%.0f%% redder", -percent)
                                   : "color unchanged";
        pick.detail += percent > 0   ? format("Its frequency is up %.0f%%, so it looks bluer and brighter.", percent)
                       : percent < 0 ? format("Its frequency is down %.0f%%, so it looks redder and dimmer.", -percent)
                                     : "Its color is unchanged.";
    } else if (path.end == PathEnd::Sky) {
        pick.title = "Light from the sky";
        pick.brief = degrees < 3 ? "came straight" : format("turned %.0f\u00b0", degrees);
        pick.detail = format("It passed %.1f GM/c\u00b2 from the center of the hole and ", path.nearest) + turned + ".";
    } else {
        pick.title = "No light";
        pick.brief = "leads into the hole";
        pick.detail = "This direction leads into the hole, so nothing reaches you from it.";
    }
}

}  // namespace

void App::pickAt(glm::vec2 share) {
    if (settings.lightPaths || fall_) return;
    camera.hold();
    const glm::ivec2 size(size_);
    const glm::vec2 uv(share.x, 1 - share.y);
    using Source = Renderer::Source;
    const Source source = renderer.sourceAt(settings, camera, time, size, uv);
    Pick pick;
    pick.at = share;
    pick.number = ++picks_;
    pick.direction = (uv * 2.0f - 1.0f - renderer.framing.center()) * renderer.framing.tangent(settings.fovDegrees, size);
    const bool ends = source.kind == Source::Disk || source.kind == Source::Ship;
    pick.path = ends ? tracePath(camera, settings.spin, pick.direction, source.along)
                     : tracePath(camera, settings.spin, pick.direction);
    describe(pick, source, camera.position().z > 0, settings.spin);
    if (source.kind == Source::Ship) pick.path.end = PathEnd::Sky;  // drawn in the plain color
    pick_ = std::move(pick);
    pickedFor_ = {settings.spin, settings.diskOuter};
}

void App::showPickedPath() {
    if (!pick_ || pick_->aside) return;
    Pick pick = std::move(*pick_);
    setLightPaths(true);
    pick.aside = true;
    pick_ = std::move(pick);
    frameLightPaths();
}

void App::closePick() {
    if (pick_ && pick_->aside) setLightPaths(false);
    pick_.reset();
}

// Whether light paths spread sideways, and so are best seen from above.
bool App::fromAbove() const {
    if (pick_ && pick_->aside) return std::abs(pick_->direction.x) > std::abs(pick_->direction.y);
    return settings.horizontalFan;
}

void App::handleMouse(float viewHeight, bool pointerOnPanel) {
    glm::dvec2 at;
    glfwGetCursorPos(window_, &at.x, &at.y);
    const bool down = glfwGetMouseButton(window_, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
    // A drag belongs to whatever it started on: a panel or the view.
    if (down && !pressed_) dragging_ = !pointerOnPanel;
    else if (down && dragging_ && !pinching_) {
        if (fall_ && fall_->path) {
            // The scene follows the pointer.
            glm::vec2& look = fall_->lookGoal;
            look += glm::vec2(-1, 1) * glm::vec2(at - cursor_) * (2.5f / std::max(viewHeight, 1.0f));
            look.y = std::clamp(look.y, -1.5f, 1.5f);
        } else if (!fall_) {
            camera.drag(at - cursor_, viewHeight);
        }
    }
    if (!down) dragging_ = false;
    pressed_ = down;
    cursor_ = at;
}

void App::view(float inclinationDegrees, float distance) {
    endFall();
    if (settings.lightPaths) setEye(inclinationDegrees, distance);
    else camera.set(inclinationDegrees, distance);
}

void App::setLightPaths(bool on) {
    pick_.reset();
    endFall();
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
    pick_.reset();
    eye.set(inclinationDegrees, distance);
    eye.jump();
    if (settings.lightPaths) frameLightPaths();
}

void App::setFan(bool horizontal) {
    pick_.reset();
    settings.horizontalFan = horizontal;
    if (settings.lightPaths) frameLightPaths();
}

// Looks across the fan, with the eye at the right and the hole to the left.
void App::frameLightPaths() {
    const float inclination = fromAbove() ? 14.0f : 84.0f;
    camera.setAzimuth(eye.goalAzimuth() - 1.5707963f);
    camera.set(inclination, 40);
    OrbitCamera side = camera;
    side.jump();
    const glm::vec2 at(dot(eye.position(), side.right()), dot(eye.position(), side.up()));
    const float nearer = -float(dot(eye.position(), side.forward()));
    const glm::vec2 open = size_ * glm::vec2(1 - insets_.x - insets_.z, 1 - insets_.y - insets_.w);
    const glm::vec2 tangent = std::tan(glm::radians(settings.fovDegrees) / 2) * open / std::max(1.0f, std::min(open.x, open.y));
    // Fit a box around the hole and the eye into the free part of the window.
    // The eye looks further out when it is nearer to the camera than the hole,
    // which depends on the distance, so close in on both together.
    glm::vec2 low, high;
    float distance = 40;
    for (int i = 0; i < 8; ++i) {
        const glm::vec2 seen = at * distance / std::max(distance - nearer, 0.2f * distance);
        low = min(glm::vec2(-10), seen - 3.0f);
        high = max(glm::vec2(10, 9), seen + 3.0f);
        const glm::vec2 need = (high - low) * 0.5f / tangent;
        distance = std::min(std::max(need.x, need.y), OrbitCamera::kMaxDistance);
    }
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
    pick_.reset();
    endFall();
    camera.set(inclinationDegrees, distance);
    camera.setAzimuth(glm::radians(azimuthDegrees));
    camera.jump();
}

void App::startFall() {
    if (fall_) return;
    pick_.reset();
    setLightPaths(false);
    fall_.emplace();
    settings.paused = false;
    // Start clear of the gas, which would hide the way in.
    const float inclination = camera.goalInclinationDegrees();
    const float clear = glm::degrees(std::asin(1.3f * settings.diskThickness + 0.02f));
    if (std::abs(inclination - 90) < clear) camera.set(inclination > 90 ? 90 + clear : 90 - clear, camera.goalDistance());
}

void App::stopFall() {
    if (!fall_) return;
    if (fall_->path) fall_->stopping = true;
    else endFall();
}

void App::endFall() {
    fall_.reset();
    fallMoment_.reset();
    renderer.faller.reset();
}

void App::fallTo(double seconds) {
    startFall();
    camera.jump();
    fall_->path.emplace(camera.position(), settings.spin);
    fall_->seconds = std::min(seconds, Fall::kSeconds);
    fall_->startTime = time;
    showFall();
}

void App::continueFall(float seconds) {
    if (!fall_) {
        renderer.fade = std::min(1.0f, renderer.fade + seconds / 0.8f);
        return;
    }
    if (!fall_->path) {
        if (camera.moving()) return;
        fall_->path.emplace(camera.position(), settings.spin);
        fall_->startTime = time;
    }
    if (fall_->path->spin() != double(settings.spin)) fall_->stopping = true;
    if (!settings.paused && !fall_->stopping) fall_->seconds += seconds;
    fall_->look += (1 - std::exp(-10 * seconds)) * (fall_->lookGoal - fall_->look);
    if (fall_->stopping) renderer.fade -= seconds / 0.4f;
    else renderer.fade = float(std::min(1.0, (Fall::kSeconds - fall_->seconds) / 1.5));
    if (renderer.fade <= 0) {
        renderer.fade = 0;
        endFall();
        return;
    }
    if (!fall_->stopping) showFall();
}

void App::showFall() {
    const Fall& path = *fall_->path;
    const Fall::Moment m = path.at(fall_->seconds);
    time = fall_->startTime + m.time;
    // The dark part soon fills an ordinary view, so take in more and more.
    const float near = float(std::log(path.startRadius() / m.r) / std::log(path.startRadius() / kerr::horizon(path.spin())));
    const float wide = glm::mix(settings.fovDegrees, 105.0f, glm::smoothstep(0.1f, 1.0f, near));
    // Falling brightens the light ahead; eyes would adapt, and so does this.
    renderer.faller = {m.x, path.frame(m, fall_->look.x, fall_->look.y), path.startRadius(), path.shiftAtRest(), wide,
                       std::exp(-0.8f * glm::smoothstep(0.2f, 1.0f, near))};
    fallMoment_ = m;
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

void App::draw(glm::ivec2 size, float scale, float fresh, float pixel, bool still) {
    renderer.draw(settings, camera, time, size, scale, fresh, still);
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
    const bool one = pick_ && pick_->aside;
    renderer.drawLines(buildLines(one ? std::vector{pick_->path} : paths_, sphere, project, size, 9 * pixel), float(std::fmod(clock_, 1000.0)), pixel);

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
    if (click_) {
        if (!pointerOnPanel) pickAt(*click_ / glm::dvec2(windowSize));
        click_.reset();
    }
    if (settings.autoOrbit && !dragging_ && !pick_ && !fall_) camera.rotate(0.06f * dt);
    camera.update(dt);
    if (!settings.paused && !fallMoment_) time += double(dt) * settings.speed;
    continueFall(dt);

    const bool easing = length(insets_ - renderer.framing.insets) + length(shift_ - renderer.framing.shift) > 1e-3f;
    // What a pick says holds only for the view and hole it was made in.
    if (pick_ && pickedFor_ != glm::vec2(settings.spin, settings.diskOuter)) pick_.reset();
    if (pick_ && !pick_->aside && (camera.moving() || easing)) pick_.reset();
    ease(dt);
    const float scale = settings.autoResolution ? scaler_.update(elapsed) : settings.renderScale;
    const bool still = !camera.moving() && !easing && !(fall_ && (!settings.paused || length(fall_->lookGoal - fall_->look) > 1e-3f));
    draw(size, scale, still ? 0.2f : 0.6f, pixel_, still);
    overlay.framesPerSecond = 1 / frameSeconds_;
    overlay.renderScale = scale;
    return true;
}
