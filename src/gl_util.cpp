#include "gl_util.h"

#include <stdexcept>
#include <utility>

#include "embedded.h"

namespace {

GLuint compile(GLenum type, const std::string& source, const std::string& label) {
    GLuint shader = glCreateShader(type);
    const char* text = source.c_str();
    glShaderSource(shader, 1, &text, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096] = {};
        glGetShaderInfoLog(shader, sizeof log, nullptr, log);
        glDeleteShader(shader);
        throw std::runtime_error("Shader " + label + " failed to compile:\n" + log);
    }
    return shader;
}

std::string load(std::string_view name) {
    std::string_view text = embeddedFile(name);
    if (text.empty()) throw std::runtime_error("Missing shader " + std::string(name));
    return std::string(text);
}

}  // namespace

Program::Program(std::initializer_list<std::string_view> fragmentFiles, std::string_view vertexFile) {
    const std::string header =
        "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n";
    std::string fragment = header, label;
    for (std::string_view name : fragmentFiles) {
        fragment += load(name) + "\n";
        label += (label.empty() ? "" : " + ") + std::string(name);
    }
    GLuint vs = compile(GL_VERTEX_SHADER, header + load(vertexFile), std::string(vertexFile));
    GLuint fs = compile(GL_FRAGMENT_SHADER, fragment, label);
    id_ = glCreateProgram();
    glAttachShader(id_, vs);
    glAttachShader(id_, fs);
    glLinkProgram(id_);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(id_, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[4096] = {};
        glGetProgramInfoLog(id_, sizeof log, nullptr, log);
        throw std::runtime_error("Program " + label + " failed to link:\n" + log);
    }
}

Program::~Program() {
    if (id_) glDeleteProgram(id_);
}

Program::Program(Program&& other) noexcept
    : id_(std::exchange(other.id_, 0)), locations_(std::move(other.locations_)) {}

Program& Program::operator=(Program&& other) noexcept {
    std::swap(id_, other.id_);
    std::swap(locations_, other.locations_);
    return *this;
}

GLint Program::uniform(const std::string& name) const {
    auto [it, inserted] = locations_.try_emplace(name, -1);
    if (inserted) it->second = glGetUniformLocation(id_, name.c_str());
    return it->second;
}

void drawFullscreen() { glDrawArrays(GL_TRIANGLES, 0, 3); }
