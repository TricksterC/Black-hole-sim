#pragma once
#include <glm/glm.hpp>
#include <vector>

#include "camera.h"

// Paths of the light an observer sees, for the explanatory overlay.
enum class PathEnd {
    Sky,   // light from the distant sky
    Disk,  // light from the accretion disk
    Hole,  // traces back to the horizon, so no light arrives this way
};

struct LightPath {
    PathEnd end;
    std::vector<glm::dvec3> points;  // from the eye outwards
    double turned = 0;    // how far the light's direction swung, in radians
    double nearest = 0;   // smallest distance from the hole's center
    double shift = 1;     // for the disk: frequency seen over frequency sent
};

enum class Fan { Vertical, Horizontal };

// Traces a fan of view directions back from an eye that looks at the hole.
std::vector<LightPath> traceLightPaths(const OrbitCamera& eye, double spin, double diskOuter, Fan fan);

// Traces a single direction, given as tangents to the right and up from
// straight ahead. Passes through the disk `crossings` times before stopping at
// it; a negative number ignores the disk.
LightPath tracePath(const OrbitCamera& eye, double spin, double diskOuter, glm::dvec2 direction, int crossings);

// Cuts a path short where it comes closest to a place.
void endNear(LightPath& path, glm::dvec3 place);

// A vertex of a glowing screen-space line; see shaders/lines.vert.
struct LineVertex {
    glm::vec2 ndc;
    glm::vec2 shape;     // across the line in pixels; for dots, both axes
    float along;         // distance from the eye in GM/c^2
    float kind;          // PathEnd, or one of the values below
    float seed;          // offsets the pulses of each path
    static constexpr float kRing = 3, kDot = 4;
};

// Maps a world position to normalized device coordinates; false if behind.
struct Projection {
    glm::dvec3 position, right, up, forward;
    glm::dvec2 tangent, center;
    bool operator()(glm::dvec3 world, glm::vec2& ndc) const;
};

// Triangles for the paths, a dot at each place on the disk, and a circle of
// radius `photonSphere` facing the camera.
std::vector<LineVertex> buildLines(const std::vector<LightPath>& paths, double photonSphere,
                                   const Projection& projection, glm::vec2 pixels, float halfWidth);
