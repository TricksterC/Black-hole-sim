#include "ship.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
constexpr float kTau = 2 * std::numbers::pi_v<float>;
constexpr float kCruiseRate = 0.35f;
constexpr float kTumbleRate = 68 * kTau / 60;  // 68 turns a minute
constexpr float kFarAt = 2.3f;                 // lander's distance when waiting

// Start of each part of the docking, in seconds.
constexpr float kMatch = 5, kApproach = 13, kDocked = 20, kBurn = 28, kEnd = 34;

float ramp(float from, float to, float t) {
    const float x = std::clamp((t - from) / (to - from), 0.0f, 1.0f);
    return x * x * (3 - 2 * x);
}
}  // namespace

void ShipScene::start() {
    clock_ = 0;
    phase_ = Phase::Undock;
}

void ShipScene::stop() {
    phase_ = Phase::Cruise;
    ringRate_ = landerRate_ = kCruiseRate;
    landerAngle_ = ringAngle_;
    landerAt_ = kDockedAt;
    jets_ = engine_ = 0;
}

void ShipScene::update(float seconds, double simulatedSeconds, double spin) {
    azimuth_ += simulatedSeconds / (std::pow(kOrbit, 1.5) + spin);
    if (playing()) {
        clock_ += seconds;
        const float t = clock_;
        phase_ = t < kMatch ? Phase::Undock : t < kApproach ? Phase::Match : t < kDocked ? Phase::Approach
               : t < kBurn ? Phase::Docked : Phase::Burn;
        if (t >= kEnd) stop();
        else {
            const float before = landerRate_;
            const float slowed = ramp(kDocked + 0.8f, kBurn - 0.5f, t);
            ringRate_ = kCruiseRate + (kTumbleRate - kCruiseRate) * ramp(0.4f, 4.0f, t) * (1 - slowed);
            const float matched = ramp(kMatch, kApproach - 2.5f, t);
            landerRate_ = t < kMatch ? kCruiseRate * (1 - ramp(0, 2, t)) : ringRate_ * matched;
            landerAt_ = kDockedAt + (kFarAt - kDockedAt) * ramp(0, 4, t) * (1 - ramp(kApproach, kDocked, t));
            jets_ = std::min(1.0f, std::abs(landerRate_ - before) / std::max(seconds, 1e-3f) / 1.2f);
            engine_ = ramp(kBurn, kBurn + 1.5f, t) * (1 - ramp(kEnd - 2, kEnd, t));
        }
    }
    ringAngle_ += ringRate_ * seconds;
    landerAngle_ += landerRate_ * seconds;
    if (clock_ >= kDocked || !playing()) landerAngle_ = ringAngle_;
    else if (clock_ > kApproach - 2.5f) {
        // Spinning at the same rate; now line up the docking ports.
        const float off = std::remainder(ringAngle_ - landerAngle_, kTau);
        landerAngle_ += off * (1 - std::exp(-1.5f * seconds));
    }
    // Keep the angles small so they stay precise.
    if (ringAngle_ > kTau) { ringAngle_ -= kTau; landerAngle_ -= kTau; }
}

glm::dvec3 ShipScene::position() const {
    const double t = glm::radians(kInclinationDegrees);
    return kOrbit * glm::dvec3(std::sin(t) * std::cos(azimuth_), std::sin(t) * std::sin(azimuth_), std::cos(t));
}

glm::dmat3 ShipScene::axes() const {
    const glm::dvec3 out(std::cos(azimuth_), std::sin(azimuth_), 0), along(-out.y, out.x, 0);
    // Mostly along the orbit, turned so the ring opens towards a chasing view.
    const glm::dvec3 axis = normalize(0.80 * along + 0.55 * out + glm::dvec3(0, 0, 0.22));
    const glm::dvec3 side = normalize(cross(glm::dvec3(0, 0, 1), axis));
    return {side, cross(axis, side), axis};
}

float ShipScene::ringRpm() const { return ringRate_ * 60 / kTau; }
float ShipScene::landerRpm() const { return landerRate_ * 60 / kTau; }
