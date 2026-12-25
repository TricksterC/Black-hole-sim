#include "ui.h"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <algorithm>
#include <cstdio>
#include <string_view>

#include "embedded.h"
#include "kerr.h"
#include "window.h"

Ui::Ui(GLFWwindow* window) {
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;

    float scale, unused;
    glfwGetWindowContentScale(window, &scale, &unused);
    const std::string_view font = embeddedFile("Roboto-Medium.ttf");
    ImFontConfig config;
    config.FontDataOwnedByAtlas = false;
    io.Fonts->AddFontFromMemoryTTF(const_cast<char*>(font.data()), int(font.size()), 15 * scale, &config);

    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 8;
    style.FrameRounding = style.GrabRounding = 4;
    style.WindowBorderSize = 0;
    style.WindowPadding = {14, 12};
    style.FramePadding = {8, 4};
    style.ItemSpacing = {8, 7};
    style.GrabMinSize = 12;
    style.ScaleAllSizes(scale);
    auto color = [&](ImGuiCol id, float r, float g, float b, float a) { style.Colors[id] = {r, g, b, a}; };
    color(ImGuiCol_WindowBg, 0.05f, 0.05f, 0.06f, 0.82f);
    color(ImGuiCol_TitleBg, 0.05f, 0.05f, 0.06f, 0.82f);
    color(ImGuiCol_TitleBgActive, 0.05f, 0.05f, 0.06f, 0.82f);
    color(ImGuiCol_TitleBgCollapsed, 0.05f, 0.05f, 0.06f, 0.70f);
    color(ImGuiCol_FrameBg, 1, 1, 1, 0.08f);
    color(ImGuiCol_FrameBgHovered, 1, 1, 1, 0.13f);
    color(ImGuiCol_FrameBgActive, 1, 1, 1, 0.17f);
    color(ImGuiCol_SliderGrab, 0.93f, 0.63f, 0.30f, 1);
    color(ImGuiCol_SliderGrabActive, 1.00f, 0.74f, 0.42f, 1);
    color(ImGuiCol_CheckMark, 0.93f, 0.63f, 0.30f, 1);
    color(ImGuiCol_Button, 1, 1, 1, 0.10f);
    color(ImGuiCol_ButtonHovered, 1, 1, 1, 0.18f);
    color(ImGuiCol_ButtonActive, 0.93f, 0.63f, 0.30f, 0.6f);
    color(ImGuiCol_Header, 1, 1, 1, 0.06f);
    color(ImGuiCol_HeaderHovered, 1, 1, 1, 0.12f);
    color(ImGuiCol_HeaderActive, 1, 1, 1, 0.16f);

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 300 es");
}

bool Ui::wantsMouse() const { return visible && ImGui::GetIO().WantCaptureMouse; }
bool Ui::wantsKeyboard() const { return visible && ImGui::GetIO().WantTextInput; }

namespace {

void drawLabels(const Overlay& overlay, ImVec2 screen) {
    ImDrawList* list = ImGui::GetBackgroundDrawList();
    auto text = [&](const Overlay::Label& label, const char* words, float below) {
        if (!label.visible) return ImVec2(0, 0);
        const ImVec2 at(label.at.x * screen.x, label.at.y * screen.y);
        const ImVec2 size = ImGui::CalcTextSize(words);
        list->AddText({at.x - size.x / 2, at.y + below * size.y}, IM_COL32(220, 226, 235, 255), words);
        return at;
    };
    text(overlay.photonSphere, "Photon sphere", 0.3f);
    if (overlay.eye.visible) {
        const ImVec2 at = text(overlay.eye, "You", -1.9f);
        const float r = ImGui::GetFontSize() * 0.45f;
        const ImU32 blue = IM_COL32(160, 205, 255, 255);
        list->AddEllipse(at, {r * 1.9f, r}, blue, 0, 0, 2);
        list->AddCircleFilled(at, r * 0.5f, blue);
    }
}

void drawPick(App& app, ImVec2 screen) {
    if (!app.pick()) return;
    const Pick& pick = *app.pick();
    const float em = ImGui::GetFontSize();
    if (pick.aside) {
        ImGui::SetNextWindowPos({screen.x / 2, screen.y - em}, ImGuiCond_Always, {0.5f, 1});
    } else {
        const ImVec2 at(pick.at.x * screen.x, pick.at.y * screen.y);
        ImGui::GetBackgroundDrawList()->AddCircle(at, 0.7f * em, IM_COL32(255, 243, 227, 255), 0, 2);
        const bool left = at.x > screen.x - 24 * em;
        ImGui::SetNextWindowPos({at.x + (left ? -1.5f : 1.5f) * em, at.y}, ImGuiCond_Always, {left ? 1.0f : 0.0f, 0.5f});
    }
    const auto flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove;
    bool show = false, close = false;
    if (ImGui::Begin("Picked light", nullptr, flags)) {
        ImGui::PushTextWrapPos(20 * em);
        ImGui::TextUnformatted(pick.title.c_str());
        ImGui::TextDisabled("%s", pick.detail.c_str());
        ImGui::PopTextWrapPos();
        if (!pick.aside) {
            show = ImGui::Button("Show its path");
            ImGui::SameLine();
        }
        close = ImGui::Button(pick.aside ? "Back to my view" : "Close");
    }
    ImGui::End();
    if (show) app.showPickedPath();
    if (close) app.closePick();
}

}  // namespace

void Ui::notify(std::string text) {
    notice_ = std::move(text);
    noticeUntil_ = glfwGetTime() + 5;
}

void Ui::draw(App& app) {
    if (!visible) return;
    Settings& s = app.settings;
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const float em = ImGui::GetFontSize();
    drawLabels(app.overlay, screen);
    drawPick(app, screen);
    if (glfwGetTime() < noticeUntil_) {
        const float width = ImGui::CalcTextSize(notice_.c_str()).x;
        ImGui::GetForegroundDrawList()->AddText({(screen.x - width) / 2, screen.y - 2.5f * em}, IM_COL32(236, 230, 222, 255),
                                                notice_.c_str());
    }
    ImGui::SetNextWindowPos({em * 0.8f, em * 0.8f}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowCollapsed(screen.x < 600, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints({0, 0}, {screen.x, std::max(100.0f, screen.y - 1.6f * em)});
    if (ImGui::Begin("Black hole", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::PushItemWidth(em * 11);
        const auto clamp = ImGuiSliderFlags_AlwaysClamp;

        ImGui::SliderFloat("Spin", &s.spin, 0, 0.998f, "%.3f", clamp);
        ImGui::TextDisabled("Horizon %.2f   Disk inner edge %.2f GM/c\xc2\xb2", kerr::horizon(s.spin), kerr::isco(s.spin));

        if (ImGui::Button("Edge-on")) app.view(82, 28);
        ImGui::SameLine();
        if (ImGui::Button("From above")) app.view(25, 36);
        ImGui::SameLine();
        if (ImGui::Button("Close")) app.view(76, 11);
        ImGui::Checkbox("Orbit slowly", &s.autoOrbit);
        if (ImGui::Button(app.falling() ? "Stop falling" : "Fall in")) app.falling() ? app.stopFall() : app.startFall();
        if (const auto& fall = app.fallMoment()) {
            // For a hole as heavy as the one in the middle of our galaxy.
            const auto clock = [](const char* name, double time) {
                const int seconds = int(time * 21.2);
                ImGui::TextDisabled("%s %d:%02d:%02d", name, seconds / 3600, seconds / 60 % 60, seconds % 60);
            };
            ImGui::TextDisabled("%.2f GM/c\xc2\xb2 from the center%s", fall->r,
                                fall->r < kerr::horizon(s.spin) ? ", inside the horizon" : "");
            clock("Your clock", fall->ownTime);
            clock("Clock far away", fall->farTime);
        }
        if (ImGui::Button("Save image")) saveRequested_ = true;

        if (ImGui::CollapsingHeader("Light paths", ImGuiTreeNodeFlags_DefaultOpen)) {
            bool on = s.lightPaths;
            if (ImGui::Checkbox("Show how light reaches you", &on)) app.setLightPaths(on);
            if (on) {
                int fan = s.horizontalFan;
                bool changed = ImGui::RadioButton("Up and down", &fan, 0);
                ImGui::SameLine();
                changed |= ImGui::RadioButton("Side to side", &fan, 1);
                if (changed) app.setFan(fan == 1);
                float inclination = app.eye.goalInclinationDegrees(), distance = app.eye.goalDistance();
                changed = ImGui::SliderFloat("Eye angle", &inclination, 2, 178, "%.0f deg", clamp);
                changed |= ImGui::SliderFloat("Eye distance", &distance, 8, 60, "%.0f", clamp);
                if (changed) app.setEye(inclination, distance);
                ImGui::TextColored({0.55f, 0.76f, 1, 1}, "Light from the sky");
                ImGui::TextColored({1, 0.72f, 0.34f, 1}, "Light from the disk");
                ImGui::TextColored({0.98f, 0.42f, 0.36f, 1}, "Leads into the hole: no light, so dark");
            }
        }
        if (ImGui::CollapsingHeader("Look", ImGuiTreeNodeFlags_DefaultOpen)) {
            if (ImGui::Button("Strict physics")) s.setStrict();
            ImGui::SameLine();
            if (ImGui::Button("Cinematic")) s.setCinematic();
            ImGui::SliderFloat("Soften Doppler", &s.cinematic, 0, 1, "%.2f", clamp);
            ImGui::SliderFloat("Bloom", &s.bloom, 0, 2, "%.2f", clamp);
            ImGui::SliderFloat("Exposure", &s.exposure, 0.1f, 5, "%.2f", clamp | ImGuiSliderFlags_Logarithmic);
            ImGui::SliderFloat("Stars", &s.starBrightness, 0, 3, "%.2f", clamp);
        }
        if (ImGui::CollapsingHeader("Disk")) {
            ImGui::SliderFloat("Outer edge", &s.diskOuter, 10, 40, "%.1f", clamp);
            ImGui::SliderFloat("Peak temp.", &s.diskKelvin, 2500, 20000, "%.0f K", clamp | ImGuiSliderFlags_Logarithmic);
            ImGui::SliderFloat("Brightness", &s.diskBrightness, 0, 8, "%.2f", clamp);
            ImGui::SliderFloat("Opacity", &s.diskOpacity, 0, 1, "%.2f", clamp);
            ImGui::SliderFloat("Thickness", &s.diskThickness, 0, 0.2f, "%.2f", clamp);
            ImGui::SliderFloat("Speed", &s.speed, 0, 30, "%.1f", clamp);
            ImGui::Checkbox("Pause", &s.paused);
            ImGui::Checkbox("Light delay", &s.lightDelay);
        }
        if (ImGui::CollapsingHeader("Quality")) {
            int quality = int(s.quality);
            if (ImGui::Combo("Ray steps", &quality, "Low\0Medium\0High\0Ultra\0")) s.setQuality(Quality(quality));
            ImGui::Checkbox("Automatic resolution", &s.autoResolution);
            if (!s.autoResolution) ImGui::SliderFloat("Resolution", &s.renderScale, 0.25f, 1.5f, "%.2fx", clamp);
        }
        ImGui::Separator();
        ImGui::TextDisabled("%.0f fps at %.0f%% resolution", app.overlay.framesPerSecond, app.overlay.renderScale * 100);
        ImGui::TextDisabled("Drag to orbit, scroll to zoom,\nclick to see where light came from,\nS saves an image, F falls in, H hides this");
        ImGui::PopItemWidth();
    }
    ImGui::End();
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}
