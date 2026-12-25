#pragma once

// Everything the user can adjust.
struct Settings {
    float spin = 0.9f;
    float exposure = 1.0f;
    float starBrightness = 1.0f;
    float fovDegrees = 40.0f;  // across the shorter side of the view
    int maxSteps = 400;
    float stepScale = 0.08f;
};
