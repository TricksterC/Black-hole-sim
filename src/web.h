#pragma once
class App;
struct GLFWwindow;

// Browser side of the app. The controls are HTML in web/; they talk to the app
// through the functions exported at the end of web.cpp.
bool webHasTouch();
void webShowError(const char* text);
void webRun(App& app, GLFWwindow* window);
