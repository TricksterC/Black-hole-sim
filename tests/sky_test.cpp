// Checks the real sky: that stars sit where they should relative to each
// other, and that the grid finds every star near a direction.
#include "sky.h"

#include <algorithm>
#include <cmath>
#include <random>

#include "check.h"

int main() {
    const auto stars = loadStars();
    check(stars.size() > 40000, "the catalog is there");
    check(std::is_sorted(stars.begin(), stars.end(), [](auto& a, auto& b) { return a.magnitude < b.magnitude; }),
          "and sorted by brightness");
    near(stars[0].magnitude, -1.44, 0.03, "Sirius comes first");
    near(stars[1].magnitude, -0.62, 0.03, "then Canopus");
    const auto degrees = [&](int a, int b) {
        return glm::degrees(std::acos(double(dot(stars[a].direction, stars[b].direction))));
    };
    near(degrees(0, 1), 36.2, 0.1, "36 degrees apart");
    // Third is Arcturus. The way round tells a sky from its mirror image.
    const float turn = dot(cross(stars[0].direction, stars[1].direction), stars[2].direction);
    near(turn, 0.501, 0.005, "and the sky is not mirrored");

    const StarGrid grid = arrangeStars(stars);
    std::mt19937 random(1);
    std::normal_distribution<float> normal;
    int missed = 0, seen = 0;
    for (int i = 0; i < 2000; ++i) {
        const glm::vec3 d = normalize(glm::vec3(normal(random), normal(random), normal(random)));
        glm::vec2 at;
        const int face = cubeFace(d, at);
        const glm::ivec2 cell = min(glm::ivec2(at * float(StarGrid::kCells)), StarGrid::kCells - 1);
        const glm::vec2 list = grid.cells[size_t(face * StarGrid::kCells + cell.y) * StarGrid::kCells + cell.x];
        for (const Star& star : stars) {
            // The widest a star is drawn: 3.5 times the largest width in sky.glsl.
            if (length(star.direction - d) > 0.0035f * 3.5f * 0.5f) continue;
            ++seen;
            bool found = false;
            for (int k = 0; k < int(list.y); ++k)
                found = found || glm::vec3(grid.stars[2 * (size_t(list.x) + k)]) == star.direction;
            missed += !found;
        }
    }
    std::printf("%d stars near 2000 directions, %d missed\n", seen, missed);
    check(seen > 100 && missed == 0, "the grid lists every star near a direction");
    return failures;
}
