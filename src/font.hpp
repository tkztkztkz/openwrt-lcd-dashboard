#pragma once

#include <string_view>

#include "renderer.hpp"

namespace panel {

enum class TextAlign {
    Left,
    Center,
    Right,
};

struct TextStyle {
    float capHeight = 8.0F;
    float strokeWidth = 1.0F;
    float tracking = 0.2F;
    Color color = Color::rgb(0xFFFFFF);
    TextAlign align = TextAlign::Left;
    // Auto switches to the bitmap font at and below kBitmapFontMaxCapHeight.
    // Vector is used for the large operator/header text so shrinking those
    // strings keeps the original vector shapes.
    TextMode mode = TextMode::Auto;
};

[[nodiscard]] float measureText(std::string_view text, const TextStyle& style,
                                TextMode textMode = TextMode::Auto);
void drawText(Renderer& renderer, std::string_view text, Point baseline, const TextStyle& style);

}  // namespace panel
