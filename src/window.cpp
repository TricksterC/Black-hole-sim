#include "window.h"

#include <GLES3/gl3.h>

#include <cstdio>

#ifdef __EMSCRIPTEN__
#include <emscripten/html5.h>
#include <emscripten/html5_webgl.h>
#endif

GLFWwindow* openWindow(int width, int height, bool visible) {
    glfwSetErrorCallback([](int code, const char* text) { std::fprintf(stderr, "GLFW %d: %s\n", code, text); });
    if (!glfwInit()) return nullptr;
    glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
#ifndef __EMSCRIPTEN__
    glfwWindowHint(GLFW_CONTEXT_CREATION_API, GLFW_EGL_CONTEXT_API);
#endif
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    glfwWindowHint(GLFW_VISIBLE, visible);
    glfwWindowHint(GLFW_SCALE_FRAMEBUFFER, GLFW_TRUE);
    GLFWwindow* window = glfwCreateWindow(width, height, "Spinning black hole", nullptr, nullptr);
    if (!window) return nullptr;
    glfwMakeContextCurrent(window);
#ifdef __EMSCRIPTEN__
    // Rendering to half floats is an extension in WebGL2.
    const auto context = emscripten_webgl_get_current_context();
    emscripten_webgl_enable_extension(context, "EXT_color_buffer_float");
    emscripten_webgl_enable_extension(context, "EXT_color_buffer_half_float");
#endif
    return window;
}
