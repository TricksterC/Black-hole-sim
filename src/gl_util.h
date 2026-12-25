#pragma once
#include <GLES3/gl3.h>

#include <initializer_list>
#include <string>
#include <string_view>
#include <unordered_map>

// A linked shader program built from embedded shader files.
class Program {
public:
    Program() = default;
    // Compiles the vertex file with the given fragment files joined in order.
    // Throws std::runtime_error with the driver's log on failure.
    explicit Program(std::initializer_list<std::string_view> fragmentFiles,
                     std::string_view vertexFile = "fullscreen.vert");
    ~Program();
    Program(Program&& other) noexcept;
    Program& operator=(Program&& other) noexcept;

    void use() const { glUseProgram(id_); }
    GLint uniform(const std::string& name) const;

private:
    GLuint id_ = 0;
    mutable std::unordered_map<std::string, GLint> locations_;
};

// Draws one triangle that covers the viewport. Needs a bound vertex array.
void drawFullscreen();
