#pragma once

enum class Quality { Low, Medium, High, Ultra };

// Everything the user can adjust.
struct Settings {
    float spin = 0.9f;

    float diskOuter = 20.0f;      // in GM/c^2
    float diskKelvin = 6500.0f;   // hottest gas; real disks peak far higher
    float diskBrightness = 1.6f;
    float diskOpacity = 0.95f;
    float diskThickness = 0.07f;  // height over radius; 0 is flat
    float speed = 8.0f;           // simulated GM/c^3 per second
    bool paused = false;
    bool lightDelay = true;       // show gas as it was when its light left

    float cinematic = 0.5f;       // softens Doppler contrast; 0 is physical
    float bloom = 0.5f;
    float vignette = 0.35f;
    float exposure = 1.0f;
    float starBrightness = 1.0f;

    float fovDegrees = 40.0f;     // across the shorter side of the view
    bool autoOrbit = false;

    bool lightPaths = false;      // show how light reaches the viewer
    bool horizontalFan = false;   // fan of view directions: across, not up

    Quality quality = Quality::High;
    int maxSteps = 400;
    float stepScale = 0.08f;
    float gasStep = 0.3f;         // between samples in the gas, in its heights
    bool autoResolution = true;
    float renderScale = 1.0f;     // used when autoResolution is off

    void setStrict() { cinematic = bloom = vignette = 0; }
    void setCinematic() {
        const Settings d;
        cinematic = d.cinematic;
        bloom = d.bloom;
        vignette = d.vignette;
    }
    void setQuality(Quality q) {
        quality = q;
        const int i = int(q);
        constexpr int steps[] = {200, 300, 400, 800};
        constexpr float scales[] = {0.15f, 0.11f, 0.08f, 0.05f};
        constexpr float gaps[] = {0.6f, 0.45f, 0.3f, 0.18f};
        maxSteps = steps[i];
        gasStep = gaps[i];
        stepScale = scales[i];
    }
};
