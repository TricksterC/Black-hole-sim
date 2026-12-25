#pragma once
#include <glm/glm.hpp>
#include <vector>

// Real stars, arranged so a shader can find those near any direction.
struct StarGrid {
    // The six faces of a cube around the viewer, each cut into squares.
    static constexpr int kCells = 48;  // along an edge; the same as in sky.glsl
    std::vector<glm::vec2> cells;      // first entry and count, in rows of kCells
    // Two texels a star: its direction, then its light. A star near an edge is
    // listed in every square it can shine into.
    std::vector<glm::vec4> stars;
};

struct Star {
    glm::vec3 direction;
    float magnitude;  // lower is brighter
    float color;      // B-V index: about -0.3 for blue stars to 2 for red
};
std::vector<Star> loadStars();

StarGrid arrangeStars(const std::vector<Star>& stars);

// Where a direction falls: a cube face, and a place on it from 0 to 1.
int cubeFace(glm::vec3 direction, glm::vec2& at);
