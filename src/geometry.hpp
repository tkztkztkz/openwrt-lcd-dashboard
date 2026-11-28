#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace panel {

struct Point {
    float x = 0.0F;
    float y = 0.0F;
};

struct Rect {
    float x = 0.0F;
    float y = 0.0F;
    float width = 0.0F;
    float height = 0.0F;

    [[nodiscard]] float right() const { return x + width; }
    [[nodiscard]] float bottom() const { return y + height; }
    [[nodiscard]] Point center() const { return {x + width / 2.0F, y + height / 2.0F}; }
};

struct Color {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 255;

    [[nodiscard]] static constexpr Color rgb(std::uint32_t hex, std::uint8_t alpha = 255) {
        return {
            static_cast<std::uint8_t>((hex >> 16U) & 0xFFU),
            static_cast<std::uint8_t>((hex >> 8U) & 0xFFU),
            static_cast<std::uint8_t>(hex & 0xFFU),
            alpha,
        };
    }

    [[nodiscard]] constexpr Color withAlpha(std::uint8_t alpha) const {
        return {r, g, b, alpha};
    }
};

inline float clamp01(float value) {
    return std::clamp(value, 0.0F, 1.0F);
}

inline Color mix(Color a, Color b, float t) {
    const float k = clamp01(t);
    const auto lerpChannel = [k](std::uint8_t x, std::uint8_t y) {
        return static_cast<std::uint8_t>(std::lround(
            static_cast<float>(x) + (static_cast<float>(y) - static_cast<float>(x)) * k));
    };
    return {
        lerpChannel(a.r, b.r),
        lerpChannel(a.g, b.g),
        lerpChannel(a.b, b.b),
        lerpChannel(a.a, b.a),
    };
}

}  // namespace panel
