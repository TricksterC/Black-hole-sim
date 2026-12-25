#pragma once
#include <glm/glm.hpp>
#include <vector>

// Color of a glowing body at a temperature, as linear sRGB scaled so the
// largest channel is 1.
glm::vec3 blackbodyColor(double kelvin);

// Samples evenly spaced in log temperature from 1000 K to 40000 K.
std::vector<glm::vec3> blackbodyTable(int n);
