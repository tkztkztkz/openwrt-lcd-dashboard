#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "geometry.hpp"

namespace panel {

class Canvas {
public:
    Canvas(int width, int height);

    [[nodiscard]] int width() const { return width_; }
    [[nodiscard]] int height() const { return height_; }

    void clear(Color color);
    void fillVerticalGradient(Color top, Color bottom);
    void blendPixel(int x, int y, Color source, float coverage);
    [[nodiscard]] Color pixel(int x, int y) const;
    [[nodiscard]] std::span<const std::uint8_t> pixels() const { return pixels_; }

private:
    int width_;
    int height_;
    std::vector<std::uint8_t> pixels_;
};

}  // namespace panel
