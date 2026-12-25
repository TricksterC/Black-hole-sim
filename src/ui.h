#pragma once
#include "app.h"

// The desktop control panel, drawn with Dear ImGui. The web version has its own
// in web/ui.js.
class Ui {
public:
    explicit Ui(GLFWwindow* window);

    void draw(App& app);
    bool wantsMouse() const;
    bool wantsKeyboard() const;

    bool visible = true;
};
