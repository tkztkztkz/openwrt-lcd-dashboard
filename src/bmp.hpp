#pragma once

#include <string>

#include "canvas.hpp"

namespace panel {

// Writes a standard 24-bit, bottom-up BMP file.
[[nodiscard]] bool writeBmp(const Canvas& canvas, const std::string& path, std::string& error);

}  // namespace panel
