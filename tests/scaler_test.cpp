#include "resolution_scaler.h"

#include "check.h"

namespace {

// A display that shows a frame at the next refresh after `work` finishes.
float shown(float work, float refresh) { return std::ceil(work / refresh - 1e-3f) * refresh; }

struct Result { float scale, average; int changes; };

// fullCost: seconds a frame takes at scale 1.
Result run(float fullCost, float refresh, float start, int frames, float target = 1 / 60.0f) {
    ResolutionScaler scaler(start, target);
    float sum = 0;
    int changes = 0;
    for (int i = 0; i < frames; ++i) {
        const float before = scaler.scale();
        const float t = shown(fullCost * before * before, refresh);
        changes += scaler.update(t) != before;
        if (i >= frames / 2) sum += t;
    }
    return {scaler.scale(), sum / (frames - frames / 2), changes};
}

}  // namespace

int main() {
    Result r = run(0.005f, 1 / 60.0f, 0.5f, 3000);
    check(r.scale == 1, "fast graphics reach full resolution");

    r = run(0.060f, 1 / 60.0f, 1, 6000);
    near(r.average, 1 / 60.0, 0.001, "slow graphics still reach 60 fps");
    check(r.scale > 0.42f && r.scale < 0.53f, "and use most of the available time");
    check(r.changes < 40, "without constant switching");

    // The target computers use: never below 45 fps once settled.
    for (float cost : {0.020f, 0.030f, 0.045f, 0.080f}) {
        r = run(cost, 1 / 240.0f, 0.75f, 6000, 1 / 52.0f);
        check(r.average < 1 / 45.0f, "computers settle at 45 fps or more");
    }

    r = run(0.005f, 1 / 30.0f, 1, 3000);
    check(r.scale == 1, "a 30 Hz display does not blur the image");

    r = run(0.020f, 1 / 144.0f, 1, 6000);
    // Two refreshes fit at most scale 0.83; three would miss the target.
    check(r.average < 0.0185f && r.scale > 0.75f, "works on high refresh displays");
    return failures;
}
