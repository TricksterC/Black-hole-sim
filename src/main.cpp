#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <cstdio>
#include <exception>
#include <memory>

#include "gl_util.h"

#ifdef __EMSCRIPTEN__
#include <GLFW/emscripten_glfw3.h>
#include <emscripten.h>
#endif

namespace {

struct App {
    GLFWwindow* window = nullptr;
    GLuint vao = 0;
    Program program;

    void frame() {
        glfwPollEvents();
        int w = 0, h = 0;
        glfwGetFramebufferSize(window, &w, &h);
        glViewport(0, 0, w, h);
        program.use();
        drawFullscreen();
        glfwSwapBuffers(window);
    }
};

int run() {
    glfwSetErrorCallback([](int code, const char* text) { std::fprintf(stderr, "GLFW %d: %s\n", code, text); });
    if (!glfwInit()) return 1;
    glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
    glfwWindowHint(GLFW_CONTEXT_CREATION_API, GLFW_EGL_CONTEXT_API);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    static App app;
    app.window = glfwCreateWindow(1280, 720, "Black hole", nullptr, nullptr);
    if (!app.window) return 1;
    glfwMakeContextCurrent(app.window);
    glGenVertexArrays(1, &app.vao);
    glBindVertexArray(app.vao);
    app.program = Program({"trace.frag"});
#ifdef __EMSCRIPTEN__
    emscripten_glfw_make_canvas_resizable(app.window, "window", nullptr);
    emscripten_set_main_loop([] { app.frame(); }, 0, false);
#else
    while (!glfwWindowShouldClose(app.window)) app.frame();
#endif
    return 0;
}

}  // namespace

int main() {
    try {
        return run();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
}
