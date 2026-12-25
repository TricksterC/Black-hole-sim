#pragma once
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

// Opens a window with an OpenGL ES 3 context, or returns null.
GLFWwindow* openWindow(int width, int height, bool visible);
