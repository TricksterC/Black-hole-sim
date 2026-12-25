#include "blackbody.h"

#include <algorithm>
#include <cmath>

glm::vec3 blackbodyColor(double kelvin) {
    // CIE 1931 color matching, multi-lobe fit from Wyman, Sloan & Shirley 2013.
    auto lobe = [](double x, double mean, double below, double above) {
        const double t = (x - mean) / (x < mean ? below : above);
        return std::exp(-0.5 * t * t);
    };
    glm::dvec3 xyz(0);
    for (double nm = 380; nm <= 780; nm += 5) {
        const double power = std::pow(nm / 560, -5) / std::expm1(1.438777e7 / (nm * kelvin));
        xyz += power * glm::dvec3(
            1.056 * lobe(nm, 599.8, 37.9, 31.0) + 0.362 * lobe(nm, 442.0, 16.0, 26.7) - 0.065 * lobe(nm, 501.1, 20.4, 26.2),
            0.821 * lobe(nm, 568.8, 46.9, 40.5) + 0.286 * lobe(nm, 530.9, 16.3, 31.1),
            1.217 * lobe(nm, 437.0, 11.8, 36.0) + 0.681 * lobe(nm, 459.0, 26.0, 13.8));
    }
    const glm::dvec3 rgb = max(glm::dvec3(
        3.2406 * xyz.x - 1.5372 * xyz.y - 0.4986 * xyz.z,
        -0.9689 * xyz.x + 1.8758 * xyz.y + 0.0415 * xyz.z,
        0.0557 * xyz.x - 0.2040 * xyz.y + 1.0570 * xyz.z), glm::dvec3(0));
    return rgb / std::max({rgb.x, rgb.y, rgb.z});
}

std::vector<glm::vec3> blackbodyTable(int n) {
    std::vector<glm::vec3> out(n);
    for (int i = 0; i < n; ++i) out[i] = blackbodyColor(1000 * std::pow(40.0, double(i) / (n - 1)));
    return out;
}
