#include "camera.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float kPoleMargin = 0.02f;  // radians kept from the spin axis
}

void OrbitCamera::carry(float radians) {
    now_.azimuth += radians;
    goal_.azimuth += radians;
}

void OrbitCamera::drag(glm::vec2 pixels, float viewHeight) {
    rate_ = kQuick;
    const float scale = 3.0f / std::max(viewHeight, 1.0f);
    goal_.azimuth -= pixels.x * scale;
    goal_.inclination = std::clamp(goal_.inclination - pixels.y * scale, kPoleMargin, 3.14159265f - kPoleMargin);
}

void OrbitCamera::zoom(float factor) {
    rate_ = kQuick;
    goal_.distance = std::clamp(goal_.distance * factor, kMinDistance, kMaxDistance);
}

void OrbitCamera::set(float inclinationDegrees, float distance) {
    rate_ = kGlide;
    goal_.inclination = std::clamp(glm::radians(inclinationDegrees), kPoleMargin, 3.14159265f - kPoleMargin);
    goal_.distance = std::clamp(distance, kMinDistance, kMaxDistance);
}

void OrbitCamera::update(float seconds) {
    const float k = 1 - std::exp(-rate_ * seconds);
    now_.azimuth += k * (goal_.azimuth - now_.azimuth);
    now_.inclination += k * (goal_.inclination - now_.inclination);
    now_.distance += k * (goal_.distance - now_.distance);
}

bool OrbitCamera::moving() const {
    return std::abs(goal_.azimuth - now_.azimuth) + std::abs(goal_.inclination - now_.inclination) +
               std::abs(goal_.distance / now_.distance - 1) > 2e-4f;
}

glm::dvec3 OrbitCamera::position() const {
    const double t = now_.inclination, a = now_.azimuth;
    return double(now_.distance) * glm::dvec3(std::sin(t) * std::cos(a), std::sin(t) * std::sin(a), std::cos(t));
}
glm::dvec3 OrbitCamera::forward() const { return -normalize(position()); }
glm::dvec3 OrbitCamera::right() const { return normalize(cross(forward(), glm::dvec3(0, 0, 1))); }
glm::dvec3 OrbitCamera::up() const { return cross(right(), forward()); }
