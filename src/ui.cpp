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

Ui::Ui(GLFWwindow* window, bool touch) : touch_(touch) {
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;

    float scale = touch ? 1.2f : 1.0f;
#ifndef __EMSCRIPTEN__
    float unused;
    glfwGetWindowContentScale(window, &scale, &unused);
#endif
    const std::string_view font = embeddedFile("Roboto-Medium.ttf");
    ImFontConfig config;
    config.FontDataOwnedByAtlas = false;
    io.Fonts->AddFontFromMemoryTTF(const_cast<char*>(font.data()), int(font.size()), 15 * scale, &config);

    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 8;
    style.FrameRounding = style.GrabRounding = 4;
    style.WindowBorderSize = 0;
    style.WindowPadding = {14, 12};
    style.FramePadding = {8, touch ? 7.0f : 4.0f};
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

void Ui::draw(Settings& s, OrbitCamera& camera, float framesPerSecond, float renderScale) {
    if (!visible) return;
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const float em = ImGui::GetFontSize();
    ImGui::SetNextWindowPos({em * 0.8f, em * 0.8f}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowCollapsed(touch_ || screen.x < 600, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints({0, 0}, {screen.x, std::max(100.0f, screen.y - 1.6f * em)});
    if (ImGui::Begin("Black hole", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::PushItemWidth(em * 11);
        const auto clamp = ImGuiSliderFlags_AlwaysClamp;

        ImGui::SliderFloat("Spin", &s.spin, 0, 0.998f, "%.3f", clamp);
        ImGui::TextDisabled("Horizon %.2f   Disk inner edge %.2f GM/c\xc2\xb2", kerr::horizon(s.spin), kerr::isco(s.spin));

        if (ImGui::Button("Edge-on")) camera.set(82, 28);
        ImGui::SameLine();
        if (ImGui::Button("From above")) camera.set(25, 36);
        ImGui::SameLine();
        if (ImGui::Button("Close")) camera.set(76, 11);
        ImGui::Checkbox("Orbit slowly", &s.autoOrbit);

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
            ImGui::SliderFloat("Speed", &s.speed, 0, 30, "%.1f", clamp);
            ImGui::Checkbox("Pause", &s.paused);
        }
        if (ImGui::CollapsingHeader("Quality")) {
            int quality = int(s.quality);
            if (ImGui::Combo("Ray steps", &quality, "Low\0Medium\0High\0Ultra\0")) s.setQuality(Quality(quality));
            ImGui::Checkbox("Automatic resolution", &s.autoResolution);
            if (!s.autoResolution) ImGui::SliderFloat("Resolution", &s.renderScale, 0.25f, 1.5f, "%.2fx", clamp);
        }
        ImGui::Separator();
        ImGui::TextDisabled("%.0f fps at %.0f%% resolution", framesPerSecond, renderScale * 100);
        ImGui::TextDisabled(touch_ ? "Drag to orbit, pinch to zoom" : "Drag to orbit, scroll to zoom, H hides this");
        ImGui::PopItemWidth();
    }
    ImGui::End();
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}
