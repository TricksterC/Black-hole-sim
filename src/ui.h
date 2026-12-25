#pragma once
#include "camera.h"
#include "settings.h"

struct GLFWwindow;

// The control panel, drawn with Dear ImGui.
class Ui {
public:
    // `touch` makes controls larger and starts with the panel folded.
    Ui(GLFWwindow* window, bool touch);

    void draw(Settings& s, OrbitCamera& camera, float framesPerSecond, float renderScale);
    bool wantsMouse() const;
    bool wantsKeyboard() const;

    bool visible = true;

private:
    bool touch_;
};
