#pragma once
#include <string>

#include "app.h"

// Writes an image as a PNG file. Throws std::runtime_error on failure.
void writePng(const std::string& path, const Image& image);
