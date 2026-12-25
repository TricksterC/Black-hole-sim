#pragma once
#include <string_view>

// Contents of a file compiled into the binary (see cmake/embed.cmake), or an
// empty view if there is no file of that name.
std::string_view embeddedFile(std::string_view name);
