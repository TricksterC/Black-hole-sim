#pragma once
#include <string>
#include <utility>

#include "app.h"

// The desktop control panel, drawn with Dear ImGui. The web version has its own
// in web/ui.js.
class Ui {
public:
    explicit Ui(GLFWwindow* window);

    void draw(App& app);
    bool wantsMouse() const;
    bool wantsKeyboard() const;

    // Shows a line of text for a few seconds.
    void notify(std::string text);
    // True once after the user asks for a picture.
    bool takeSaveRequest() { return std::exchange(saveRequested_, false); }

    bool visible = true;

private:
    bool saveRequested_ = false;
    std::string notice_;
    double noticeUntil_ = 0;
};
