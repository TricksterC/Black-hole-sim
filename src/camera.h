#pragma once
#include <glm/glm.hpp>

// Orbits the hole. Input moves a target that the view eases towards.
class OrbitCamera {
public:
    static constexpr float kMinDistance = 4.0f, kMaxDistance = 120.0f;

    void drag(glm::vec2 pixels, float viewHeight);
    void zoom(float factor);  // < 1 moves closer
    void rotate(float radians) { goal_.azimuth += radians; }
    void carry(float radians);  // turns at once, to follow something
    void set(float inclinationDegrees, float distance);
    void setAzimuth(float radians) { goal_.azimuth = radians; }
    void update(float seconds);
    void jump() { now_ = goal_; }

    // Where the view is heading, ignoring the easing.
    float goalAzimuth() const { return goal_.azimuth; }
    float goalInclinationDegrees() const { return glm::degrees(goal_.inclination); }
    float goalDistance() const { return goal_.distance; }

    glm::dvec3 position() const;
    glm::dvec3 forward() const;
    glm::dvec3 right() const;
    glm::dvec3 up() const;
    // True while the view is still visibly moving.
    bool moving() const;
    float distance() const { return now_.distance; }
    float inclinationDegrees() const { return glm::degrees(now_.inclination); }

private:
    static constexpr float kQuick = 10, kGlide = 3;
    struct State {
        float azimuth = 0, inclination = 1.396f, distance = 28;
    };
    State now_, goal_;
    float rate_ = kQuick;  // how fast the view eases, per second
};
