#include "renderer.h"

#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "blackbody.h"
#include "kerr.h"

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
    : trace_({"common.glsl", "kerr.glsl", "sky.glsl", "trace.frag"}),
      composite_({"common.glsl", "composite.frag"}) {
    glGenVertexArrays(1, &vao_);
    const auto table = blackbodyTable(256);
    blackbody_ = makeTexture(GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, GLsizei(table.size()), 1, 0, GL_RGB, GL_FLOAT, table.data());
}

glm::vec2 Renderer::tanFov(const Settings& s, glm::ivec2 size) {
    const float t = std::tan(glm::radians(s.fovDegrees) / 2);
    return t * glm::vec2(size) / float(std::max(1, std::min(size.x, size.y)));
}

void Renderer::trace(const Settings& s, const OrbitCamera& camera, glm::ivec2 size, bool shadowOnly) {
    scene_.resize(size);
    glBindFramebuffer(GL_FRAMEBUFFER, scene_.fbo);
    glViewport(0, 0, size.x, size.y);
    glDisable(GL_BLEND);
    glBindVertexArray(vao_);
    trace_.use();

    const double traceSpin = -double(s.spin);
    const glm::dvec3 position = camera.position();
    const kerr::Frame frame = kerr::staticFrame(position, camera.right(), camera.up(), camera.forward(), traceSpin);
    auto vec4 = [&](const char* name, glm::vec4 v) { glUniform4fv(trace_.uniform(name), 1, glm::value_ptr(v)); };
    vec4("uObserver", frame.observer);
    vec4("uRight", frame.right);
    vec4("uUp", frame.up);
    vec4("uForward", frame.forward);
    glUniform3fv(trace_.uniform("uCamera"), 1, glm::value_ptr(glm::vec3(position)));
    const glm::vec2 tangent = tanFov(s, size);
    glUniform2fv(trace_.uniform("uTanFov"), 1, glm::value_ptr(tangent));
    auto real = [&](const char* name, double v) { glUniform1f(trace_.uniform(name), float(v)); };
    real("uTraceSpin", traceSpin);
    real("uHorizon", kerr::horizon(traceSpin));
    real("uStepScale", s.stepScale);
    real("uEscapeRadius", std::max(100.0, 1.5 * camera.distance()));
    real("uPixelAngle", 2 * tangent.y / size.y);
    real("uStarBrightness", s.starBrightness);
    glUniform1i(trace_.uniform("uMaxSteps"), s.maxSteps);
    glUniform1i(trace_.uniform("uShadowOnly"), shadowOnly);
    bindTexture(trace_, "uBlackbody", 0, blackbody_);
    drawFullscreen();
}

std::vector<glm::vec4> Renderer::readTrace() const {
    std::vector<glm::vec4> pixels(size_t(scene_.size.x) * scene_.size.y);
    glBindFramebuffer(GL_FRAMEBUFFER, scene_.fbo);
    glReadPixels(0, 0, scene_.size.x, scene_.size.y, GL_RGBA, GL_FLOAT, pixels.data());
    return pixels;
}

void Renderer::draw(const Settings& s, const OrbitCamera& camera, glm::ivec2 size, float scale) {
    trace(s, camera, max(glm::ivec2(glm::vec2(size) * scale), glm::ivec2(1)));

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, size.x, size.y);
    composite_.use();
    glUniform1f(composite_.uniform("uExposure"), s.exposure);
    bindTexture(composite_, "uScene", 0, scene_.texture);
    drawFullscreen();
}
