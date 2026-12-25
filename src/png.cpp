#include "png.h"

#include <stdexcept>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

void writePng(const std::string& path, const Image& image) {
    if (!stbi_write_png(path.c_str(), image.size.x, image.size.y, 4, image.rgba.data(), image.size.x * 4))
        throw std::runtime_error("Could not write " + path);
}
