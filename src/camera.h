#pragma once
#include <glm/glm.hpp>

// Orbits the hole. Input moves a target that the view eases towards.
class OrbitCamera {
public:
    static constexpr float kMinDistance = 4.0f, kMaxDistance = 90.0f;

    void drag(glm::vec2 pixels, float viewHeight);
    void zoom(float factor);  // < 1 moves closer
    void rotate(float radians) { goal_.azimuth += radians; }
    void set(float inclinationDegrees, float distance, float azimuthDegrees = 0);
    void update(float seconds);
    void jump() { now_ = goal_; }

    glm::dvec3 position() const;
    glm::dvec3 forward() const;
    glm::dvec3 right() const;
    glm::dvec3 up() const;
    // True while the view is still visibly moving.
    bool moving() const;
    float distance() const { return now_.distance; }
    float inclinationDegrees() const { return glm::degrees(now_.inclination); }

private:
    struct State {
        float azimuth = 0, inclination = 1.396f, distance = 28;
    };
    State now_, goal_;
};
