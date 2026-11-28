#include "canvas.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace panel {

namespace {

std::size_t checkedByteCount(int width, int height) {
    if (width <= 0 || height <= 0) {
        throw std::invalid_argument("canvas dimensions must be positive");
    }
    return static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3U;
}

}  // namespace

Canvas::Canvas(int width, int height)
    : width_(width), height_(height), pixels_(checkedByteCount(width, height), 0U) {}

void Canvas::clear(Color color) {
    for (std::size_t i = 0; i < pixels_.size(); i += 3U) {
        pixels_[i] = color.r;
        pixels_[i + 1U] = color.g;
        pixels_[i + 2U] = color.b;
    }
}

void Canvas::fillVerticalGradient(Color top, Color bottom) {
    for (int y = 0; y < height_; ++y) {
        const float t = (static_cast<float>(y) + 0.5F) / static_cast<float>(height_);
        const Color row = mix(top, bottom, t);
        for (int x = 0; x < width_; ++x) {
            const std::size_t i = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) +
                                   static_cast<std::size_t>(x)) *
                                  3U;
            pixels_[i] = row.r;
            pixels_[i + 1U] = row.g;
            pixels_[i + 2U] = row.b;
        }
    }
}

void Canvas::blendPixel(int x, int y, Color source, float coverage) {
    if (x < 0 || y < 0 || x >= width_ || y >= height_) {
        return;
    }

    const float alpha = (static_cast<float>(source.a) / 255.0F) * clamp01(coverage);
    if (alpha <= 0.0F) {
        return;
    }

    const std::size_t i = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) +
                           static_cast<std::size_t>(x)) *
                          3U;
    const float inverse = 1.0F - alpha;
    const auto blend = [alpha, inverse](std::uint8_t dst, std::uint8_t src) {
        return static_cast<std::uint8_t>(std::lround(
            static_cast<float>(dst) * inverse + static_cast<float>(src) * alpha));
    };
    pixels_[i] = blend(pixels_[i], source.r);
    pixels_[i + 1U] = blend(pixels_[i + 1U], source.g);
    pixels_[i + 2U] = blend(pixels_[i + 2U], source.b);
}

Color Canvas::pixel(int x, int y) const {
    if (x < 0 || y < 0 || x >= width_ || y >= height_) {
        return Color::rgb(0x000000);
    }
    const std::size_t i = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) +
                           static_cast<std::size_t>(x)) *
                          3U;
    return {pixels_[i], pixels_[i + 1U], pixels_[i + 2U], 255};
}

}  // namespace panel
