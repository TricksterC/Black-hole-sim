#include "renderer.h"

#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <random>
#include <stdexcept>
#include <utility>

#include "blackbody.h"
#include "embedded.h"
#include "kerr.h"
#include "sky.h"

namespace {

GLuint makeTexture(GLint filter) {
    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return id;
}

void bindTexture(const Program& program, const char* name, int unit, GLuint texture) {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, texture);
    glUniform1i(program.uniform(name), unit);
}

}  // namespace

void Target::resize(glm::ivec2 wanted) {
    if (wanted == size) return;
    size = wanted;
    if (!texture) {
        texture = makeTexture(GL_LINEAR);
        glGenFramebuffers(1, &fbo);
    }
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, size.x, size.y, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        throw std::runtime_error("This graphics driver cannot draw to half-float textures.");
}

Renderer::Renderer()
    : trace_({"common.glsl", "kerr.glsl", "sky.glsl", "disk.glsl", "ship.glsl", "trace.frag"}),
      gather_({"gather.frag"}),
      down_({"bloom_down.frag"}),
      up_({"bloom_up.frag"}),
      composite_({"common.glsl", "composite.frag"}),
      lines_({"lines.frag"}, "lines.vert") {
    glGenVertexArrays(1, &lineVao_);
    glGenBuffers(1, &lineBuffer_);
    glBindVertexArray(lineVao_);
    glBindBuffer(GL_ARRAY_BUFFER, lineBuffer_);
    const std::pair<int, size_t> attributes[] = {
        {2, offsetof(LineVertex, ndc)}, {2, offsetof(LineVertex, shape)}, {3, offsetof(LineVertex, along)}};
    for (GLuint i = 0; i < 3; ++i) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, attributes[i].first, GL_FLOAT, GL_FALSE, sizeof(LineVertex),
                              reinterpret_cast<const void*>(attributes[i].second));
    }
    glGenVertexArrays(1, &vao_);
    const auto table = blackbodyTable(256);
    blackbody_ = makeTexture(GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, GLsizei(table.size()), 1, 0, GL_RGB, GL_FLOAT, table.data());
    disk_ = makeTexture(GL_LINEAR);
    loadSky();
    makeNoise();
}

// Smooth random values in layers, which repeat without a seam.
void Renderer::makeNoise() {
    constexpr int n = 96;
    std::vector<float> sum(size_t(n) * n * n);
    std::mt19937 random(7);
    float weight = 0.5f;
    for (int cells = 8; cells <= 32; cells *= 2, weight /= 2) {
        std::vector<float> corner(size_t(cells) * cells * cells);
        for (float& c : corner) c = float(random() % 65536) / 65535;
        // Neighboring corners and the blend between them, for each texel.
        struct Between { int a, b; float t; } between[n];
        for (int i = 0; i < n; ++i) {
            const float at = float(i * cells) / n, t = at - std::floor(at);
            between[i] = {int(at), (int(at) + 1) % cells, t * t * (3 - 2 * t)};
        }
        const auto value = [&](int x, int y, int z) { return corner[size_t(z * cells + y) * cells + x]; };
        for (int z = 0, i = 0; z < n; ++z)
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x, ++i) {
                    const Between &u = between[x], &v = between[y], &w = between[z];
                    const auto row = [&](int j, int k) { return glm::mix(value(u.a, j, k), value(u.b, j, k), u.t); };
                    sum[i] += weight * glm::mix(glm::mix(row(v.a, w.a), row(v.b, w.a), v.t),
                                                glm::mix(row(v.a, w.b), row(v.b, w.b), v.t), w.t);
                }
    }
    std::vector<unsigned char> texels(sum.size());
    std::transform(sum.begin(), sum.end(), texels.begin(), [](float v) { return (unsigned char)(v / 0.875f * 255); });
    glGenTextures(1, &noise_);
    glBindTexture(GL_TEXTURE_3D, noise_);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage3D(GL_TEXTURE_3D, 0, GL_R8, n, n, n, 0, GL_RED, GL_UNSIGNED_BYTE, texels.data());
}

void Renderer::loadSky() {
    StarGrid grid = arrangeStars(loadStars());
    starCells_ = makeTexture(GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RG32F, StarGrid::kCells, 6 * StarGrid::kCells, 0, GL_RG, GL_FLOAT,
                 grid.cells.data());
    const int across = 1024;  // even, so a star's two texels share a row
    const int rows = int((grid.stars.size() + across - 1) / across);
    grid.stars.resize(size_t(across) * rows);
    stars_ = makeTexture(GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, across, rows, 0, GL_RGBA, GL_FLOAT, grid.stars.data());

    milkyWay_ = makeTexture(GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, 768, 384, 0, GL_RGB, GL_UNSIGNED_BYTE, embeddedFile("milky_way.bin").data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glGenerateMipmap(GL_TEXTURE_2D);
}

void Renderer::updateDisk(const Settings& s) {
    if (s.spin == diskSpin_ && s.diskOuter == diskOuter_) return;
    diskSpin_ = s.spin;
    diskOuter_ = s.diskOuter;
    const auto table = kerr::diskTemperature(s.spin, s.diskOuter, 512);
    glBindTexture(GL_TEXTURE_2D, disk_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R16F, GLsizei(table.size()), 1, 0, GL_RED, GL_FLOAT, table.data());
}

glm::vec2 Framing::tangent(float fovDegrees, glm::vec2 size) const {
    const glm::vec2 open = size * glm::vec2(1 - insets.x - insets.z, 1 - insets.y - insets.w);
    return std::tan(glm::radians(fovDegrees) / 2) * size / std::max(1.0f, std::min(open.x, open.y));
}

glm::vec2 Framing::center() const {
    const glm::vec2 open(1 - insets.x - insets.z, 1 - insets.y - insets.w);
    return glm::vec2(insets.x - insets.z, insets.w - insets.y) + shift * open;
}

void Renderer::drawLines(const std::vector<LineVertex>& vertices, float clock, float pixel) {
    if (vertices.empty()) return;
    glBindVertexArray(lineVao_);
    glBindBuffer(GL_ARRAY_BUFFER, lineBuffer_);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(vertices.size() * sizeof(LineVertex)), vertices.data(), GL_STREAM_DRAW);
    lines_.use();
    glUniform1f(lines_.uniform("uClock"), clock);
    glUniform1f(lines_.uniform("uPixel"), pixel);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    glDrawArrays(GL_TRIANGLES, 0, GLsizei(vertices.size()));
    glDisable(GL_BLEND);
    glBindVertexArray(vao_);
}

Renderer::Source Renderer::sourceAt(const Settings& s, const OrbitCamera& camera, double time, glm::ivec2 size, glm::vec2 uv) {
    // One pixel is enough, aimed by shifting it from the middle of the view.
    std::swap(scene_, single_);
    trace(s, camera, time, {1, 1}, Trace::Source, uv - 0.5f, size);
    const glm::vec4 found = readTrace()[0];
    std::swap(scene_, single_);
    return {Source::Kind(std::lround(found.x)), found.y};
}

// `jitter` shifts the image as a share of its size. `viewSize` sets the shape of
// the view when it differs from the image's.
void Renderer::trace(const Settings& s, const OrbitCamera& camera, double time, glm::ivec2 size, Trace mode,
                     glm::vec2 jitter, glm::ivec2 viewSize) {
    if (viewSize.x == 0) viewSize = size;
    updateDisk(s);
    scene_.resize(size);
    glBindFramebuffer(GL_FRAMEBUFFER, scene_.fbo);
    glViewport(0, 0, size.x, size.y);
    glDisable(GL_BLEND);
    glBindVertexArray(vao_);
    trace_.use();

    const double traceSpin = faller ? s.spin : -double(s.spin);
    const glm::dvec3 position = faller ? faller->position : camera.position();
    kerr::Frame frame = faller ? faller->frame
                               : kerr::staticFrame(position, camera.right(), camera.up(), camera.forward(), traceSpin);
    if (faller) {
        // Arriving light moves against the direction it is seen in.
        frame.right = -frame.right;
        frame.up = -frame.up;
        frame.forward = -frame.forward;
    }
    auto vec4 = [&](const char* name, glm::vec4 v) { glUniform4fv(trace_.uniform(name), 1, glm::value_ptr(v)); };
    vec4("uObserver", frame.observer);
    vec4("uRight", frame.right);
    vec4("uUp", frame.up);
    vec4("uForward", frame.forward);
    glUniform3fv(trace_.uniform("uCamera"), 1, glm::value_ptr(glm::vec3(position)));
    const glm::vec2 tangent = framing.tangent(faller ? faller->fovDegrees : s.fovDegrees, viewSize), center = framing.center();
    glUniform2fv(trace_.uniform("uCenter"), 1, glm::value_ptr(center));
    glUniform2fv(trace_.uniform("uTanFov"), 1, glm::value_ptr(tangent));
    glUniform2fv(trace_.uniform("uJitter"), 1, glm::value_ptr(jitter));
    auto real = [&](const char* name, double v) { glUniform1f(trace_.uniform(name), float(v)); };
    real("uTraceSpin", traceSpin);
    real("uHorizon", kerr::horizon(traceSpin));
    real("uShiftAtRest", faller ? faller->shiftAtRest : 1);
    real("uInnerOrbit", kerr::photonOrbit(s.spin));
    glUniform1i(trace_.uniform("uFalling"), faller.has_value());
    // Counted from a straight trip from the middle, at the start of a fall.
    real("uAgeStart", faller ? -faller->startRadius - 2 * kerr::lag(faller->startRadius, s.spin) : -length(position));
    real("uStepScale", s.stepScale);
    real("uEscapeRadius", std::max(60.0, 1.2 * length(position)));
    real("uPixelAngle", 2 * tangent.y / viewSize.y * starSize);
    // A wide view packs more stars into each pixel, so they are dimmed to match.
    real("uStarBrightness", s.starBrightness * framing.tangent(s.fovDegrees, viewSize).y / tangent.y);
    real("uSpin", s.spin);
    real("uDiskInner", kerr::isco(s.spin));
    real("uDiskOuter", s.diskOuter);
    real("uDiskKelvin", s.diskKelvin);
    real("uDiskBrightness", s.diskBrightness);
    real("uDiskOpacity", s.diskOpacity);
    real("uCinematic", s.cinematic);
    // Wrap where the pattern in disk.glsl repeats, to keep precision.
    real("uTime", std::fmod(time, kTimeRepeats));
    real("uDelay", s.lightDelay);
    real("uThickness", s.diskThickness);
    real("uGasStep", s.gasStep);
    real("uDither", std::fmod(frame_ * 0.6180339887, 1.0));
    glUniform1i(trace_.uniform("uMaxSteps"), s.maxSteps);
    glUniform1i(trace_.uniform("uMode"), int(mode));
    bindTexture(trace_, "uBlackbody", 0, blackbody_);
    bindTexture(trace_, "uDiskTemperature", 1, disk_);
    bindTexture(trace_, "uStarCells", 2, starCells_);
    bindTexture(trace_, "uStars", 3, stars_);
    bindTexture(trace_, "uMilkyWay", 4, milkyWay_);
    glActiveTexture(GL_TEXTURE5);
    glBindTexture(GL_TEXTURE_3D, noise_);
    glUniform1i(trace_.uniform("uNoise"), 5);
    drawFullscreen();
}

std::vector<glm::vec4> Renderer::readTrace() const {
    std::vector<glm::vec4> pixels(size_t(scene_.size.x) * scene_.size.y);
    glBindFramebuffer(GL_FRAMEBUFFER, scene_.fbo);
    glReadPixels(0, 0, scene_.size.x, scene_.size.y, GL_RGBA, GL_FLOAT, pixels.data());
    return pixels;
}

void Renderer::bloom() {
    // Shrink the scene step by step, then add the levels back up.
    constexpr int levels = 6;
    bloom_.resize(levels);
    const Target* source = &smooth_;
    down_.use();
    for (int i = 0; i < levels; ++i) {
        Target& level = bloom_[i];
        level.resize(max(source->size / 2, glm::ivec2(1)));
        glBindFramebuffer(GL_FRAMEBUFFER, level.fbo);
        glViewport(0, 0, level.size.x, level.size.y);
        glUniform2f(down_.uniform("uTexel"), 1.0f / source->size.x, 1.0f / source->size.y);
        glUniform1i(down_.uniform("uFirst"), i == 0);
        bindTexture(down_, "uSource", 0, source->texture);
        drawFullscreen();
        source = &level;
    }
    up_.use();
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    for (int i = levels - 1; i > 0; --i) {
        const Target& small = bloom_[i];
        const Target& large = bloom_[i - 1];
        glBindFramebuffer(GL_FRAMEBUFFER, large.fbo);
        glViewport(0, 0, large.size.x, large.size.y);
        glUniform2f(up_.uniform("uTexel"), 1.0f / small.size.x, 1.0f / small.size.y);
        bindTexture(up_, "uSource", 0, small.texture);
        drawFullscreen();
    }
    glDisable(GL_BLEND);
}

void Renderer::draw(const Settings& s, const OrbitCamera& camera, double time, glm::ivec2 size, float scale,
                    float fresh, bool still) {
    // Low-discrepancy sub-pixel offsets (the R2 sequence).
    const unsigned n = frame_++ % 1024;
    const glm::vec2 jitter = fract(glm::vec2(0.7548777f, 0.5698403f) * float(n)) - 0.5f;
    const glm::ivec2 traced = max(glm::ivec2(glm::vec2(size) * scale), glm::ivec2(1));
    // Very large screens get a somewhat smaller picture, to save memory and time.
    const float most = std::min(1.0f, std::sqrt(2.4e6f / (float(size.x) * size.y)));
    const glm::ivec2 whole = max(glm::ivec2(glm::vec2(size) * std::max(most, scale)), glm::ivec2(1));
    // Stars are sized between a pixel of the frame and one of the picture.
    const float ownStarSize = starSize;
    starSize *= std::sqrt(float(traced.y) / whole.y);
    trace(s, camera, time, traced, Trace::Picture, jitter / glm::vec2(traced));
    starSize = ownStarSize;

    if (smooth_.size != whole) fresh = 1;
    smooth_.resize(whole);
    glBindFramebuffer(GL_FRAMEBUFFER, smooth_.fbo);
    glViewport(0, 0, whole.x, whole.y);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    gather_.use();
    glUniform2fv(gather_.uniform("uJitter"), 1, glm::value_ptr(jitter / glm::vec2(traced)));
    glUniform2f(gather_.uniform("uSize"), float(whole.x), float(whole.y));
    glUniform1f(gather_.uniform("uFresh"), fresh);
    glUniform1f(gather_.uniform("uGather"), still && fresh < 1);
    bindTexture(gather_, "uSource", 0, scene_.texture);
    drawFullscreen();
    glDisable(GL_BLEND);
    if (s.bloom > 0) bloom();

    glBindFramebuffer(GL_FRAMEBUFFER, output);
    glViewport(0, 0, size.x, size.y);
    composite_.use();
    glUniform1f(composite_.uniform("uExposure"), s.exposure * dim * fade * (faller ? faller->exposure : 1));
    glUniform1f(composite_.uniform("uBloomStrength"), 0.07f * s.bloom);
    glUniform1f(composite_.uniform("uVignette"), s.vignette);
    glUniform1f(composite_.uniform("uAspect"), float(size.x) / float(size.y));
    bindTexture(composite_, "uScene", 0, smooth_.texture);
    bindTexture(composite_, "uBloom", 1, s.bloom > 0 ? bloom_[0].texture : smooth_.texture);
    drawFullscreen();
}
