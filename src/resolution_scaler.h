#pragma once
#include <algorithm>
#include <cmath>

// Picks a render scale that holds a target frame time. Displays cap the frame
// rate, so spare time cannot be measured: the scaler tries a higher scale now
// and then and backs off for longer each time that fails.
class ResolutionScaler {
public:
    ResolutionScaler(float start, float targetSeconds) : scale_(start), target_(targetSeconds) {}

    // Feed every frame's duration; returns the scale for the next frame.
    float update(float seconds) {
        if (seconds > 0.25f) return scale_;  // the tab or window was hidden
        if (skip_ > 0) { --skip_; return scale_; }
        sum_ += seconds;
        if (++count_ < kWindow) return scale_;
        const float average = sum_ / kWindow;
        sum_ = 0;
        count_ = 0;
        if (wait_ > 0) --wait_;
        if (average > 1.15f * target_) slow(average);
        else fast(average);
        return scale_;
    }

    float scale() const { return scale_; }

    static constexpr float kMin = 0.35f, kMax = 1.0f;

private:
    static constexpr int kWindow = 24;

    void change(float scale) {
        scale_ = std::clamp(scale, kMin, kMax);
        skip_ = 4;  // frames already in flight
        good_ = 0;
    }

    void slow(float average) {
        if (raisedFrom_ > 0) {  // the last try was too much
            change(raisedFrom_);
            raisedFrom_ = 0;
            wait_ = backoff_;
            backoff_ = std::min(backoff_ * 2, 400);
            return;
        }
        if (stuck_) return;
        if (slowFrom_ == 0) {
            slowFrom_ = scale_;
            slowAverage_ = average;
        }
        const bool atLimit = scale_ <= std::max(kMin, 0.5f * slowFrom_);
        if (atLimit && average > 0.93f * slowAverage_) {
            // Fewer pixels did not help, so something else caps the rate, such
            // as a phone's low-power mode. Go back to the sharper image.
            change(slowFrom_);
            stuck_ = true;
            return;
        }
        change(scale_ * std::clamp(std::sqrt(target_ / average), 0.7f, 0.9f));
    }

    void fast(float average) {
        raisedFrom_ = 0;
        slowFrom_ = 0;
        stuck_ = false;
        if (average > 1.1f * target_ || scale_ >= kMax || wait_ > 0 || ++good_ < 3) return;
        const float before = scale_;
        change(scale_ * 1.12f);
        raisedFrom_ = before;
    }

    float scale_, target_;
    float sum_ = 0, raisedFrom_ = 0, slowFrom_ = 0, slowAverage_ = 0;
    int count_ = 0, skip_ = 0, good_ = 0, wait_ = 0, backoff_ = 25;
    bool stuck_ = false;
};
