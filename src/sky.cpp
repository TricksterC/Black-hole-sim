#include "sky.h"

#include <algorithm>
#include <cmath>

#include "blackbody.h"
#include "embedded.h"

namespace {

// The direction seen from one face, with the axis it faces last.
glm::vec3 turned(glm::vec3 d, int axis) {
    return axis == 0 ? glm::vec3(d.y, d.z, d.x) : axis == 1 ? glm::vec3(d.x, d.z, d.y) : d;
}

glm::vec3 starLight(const Star& star) {
    // Temperature from the color index (Ballesteros 2012).
    const double b = 0.92 * star.color;
    const double kelvin = 4600 * (1 / (b + 1.7) + 1 / (b + 0.62));
    // The true range is too wide for a screen, so narrow it.
    return blackbodyColor(kelvin) * (7.0f * std::pow(10.0f, -0.25f * star.magnitude));
}

}  // namespace

std::vector<Star> loadStars() {
    // Six bytes each; see tools/make_sky.py.
    const std::string_view data = embeddedFile("stars.bin");
    std::vector<Star> stars(data.size() / 6);
    for (size_t i = 0; i < stars.size(); ++i) {
        const auto* b = reinterpret_cast<const unsigned char*>(data.data()) + 6 * i;
        const glm::vec2 square = glm::vec2(b[0] + 256 * b[1], b[2] + 256 * b[3]) / 65535.0f * 2.0f - 1.0f;
        glm::vec3 d(square, 1 - std::abs(square.x) - std::abs(square.y));
        if (d.z < 0) {
            d.x = std::copysign(1 - std::abs(square.y), square.x);
            d.y = std::copysign(1 - std::abs(square.x), square.y);
        }
        stars[i] = {normalize(d), b[4] / 25.0f - 2, b[5] / 100.0f - 0.4f};
    }
    return stars;
}

int cubeFace(glm::vec3 d, glm::vec2& at) {
    const glm::vec3 m = abs(d);
    const int axis = m.x >= m.y && m.x >= m.z ? 0 : m.y >= m.z ? 1 : 2;
    const glm::vec3 q = turned(d, axis);
    at = glm::vec2(q) / std::abs(q.z) * 0.5f + 0.5f;
    return 2 * axis + (q.z > 0 ? 0 : 1);
}

StarGrid arrangeStars(const std::vector<Star>& stars) {
    constexpr int n = StarGrid::kCells;
    constexpr float margin = 0.3f;  // of a square; sky.glsl keeps stars smaller
    std::vector<std::vector<int>> lists(size_t(6) * n * n);
    for (size_t i = 0; i < stars.size(); ++i) {
        for (int face = 0; face < 6; ++face) {
            const glm::vec3 q = turned(stars[i].direction, face / 2) * glm::vec3(1, 1, face % 2 ? -1 : 1);
            if (q.z < 0.3f) continue;
            const glm::vec2 at = (glm::vec2(q) / q.z * 0.5f + 0.5f) * float(n);
            const glm::ivec2 low = max(glm::ivec2(floor(at - margin)), 0);
            const glm::ivec2 high = min(glm::ivec2(floor(at + margin)), n - 1);
            for (int y = low.y; y <= high.y; ++y)
                for (int x = low.x; x <= high.x; ++x) lists[size_t(face * n + y) * n + x].push_back(int(i));
        }
    }
    std::vector<glm::vec3> light(stars.size());
    std::transform(stars.begin(), stars.end(), light.begin(), starLight);
    StarGrid grid;
    for (const auto& list : lists) {
        grid.cells.emplace_back(grid.stars.size() / 2, list.size());
        for (int i : list) {
            grid.stars.emplace_back(stars[i].direction, 0);
            grid.stars.emplace_back(light[i], 0);
        }
    }
    return grid;
}
