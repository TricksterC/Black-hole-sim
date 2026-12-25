#pragma once
#include <glm/glm.hpp>

// A ring ship and its lander, circling the hole. On request they act out a
// docking: the ring tumbles, and the lander must match its spin to dock.
// Lengths inside the ships are in ring radii; the hull is drawn in ship.glsl.
class ShipScene {
public:
    enum class Phase { Cruise, Undock, Match, Approach, Docked, Burn };

    // Kerr-Schild distance of the orbit, and its angle from the spin axis.
    static constexpr double kOrbit = 15, kInclinationDegrees = 76;
    static constexpr float kScale = 0.72f;     // ring radius in GM/c^2
    static constexpr float kDockedAt = 0.62f;  // lander center along the axis

    void start();
    void stop();  // returns to a quiet, docked cruise
    // Orbital motion follows simulated time; the docking plays in real time.
    void update(float seconds, double simulatedSeconds, double spin);

    bool playing() const { return phase_ != Phase::Cruise; }
    Phase phase() const { return phase_; }
    double azimuth() const { return azimuth_; }
    glm::dvec3 position() const;
    glm::dmat3 axes() const;  // columns; the last is the docking axis

    float ringAngle() const { return ringAngle_; }
    float landerAngle() const { return landerAngle_; }
    float landerAt() const { return landerAt_; }
    float ringRpm() const;
    float landerRpm() const;
    float jets() const { return jets_; }      // attitude thrusters, 0 to 1
    float engine() const { return engine_; }  // main engines, 0 to 1

private:
    Phase phase_ = Phase::Cruise;
    double azimuth_ = -0.6;
    float clock_ = 0;  // seconds into the docking
    float ringAngle_ = 0, landerAngle_ = 0;
    float ringRate_ = 0.35f, landerRate_ = 0.35f;  // radians per second
    float landerAt_ = kDockedAt, jets_ = 0, engine_ = 0;
};
