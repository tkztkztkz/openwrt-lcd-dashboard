#pragma once

#include <string>
#include <string_view>

#include "renderer.hpp"

namespace panel {

// Render settings read from /etc/config/lcd-dashboard.  Defaults match the
// current LCD look: AA on, 0.55 px edge ramp, 0.8 px minimum stroke, and the
// bitmap font automatically taking over the small rows.
struct LcdRenderSettings {
    bool antiAliasing = true;
    float aaSoftness = 0.55F;
    float minStrokeWidth = 0.8F;
    TextMode textMode = TextMode::Auto;
    // -1 means "not present in UCI"; 0/90/180/270 are valid panel rotations.
    // Some lcd-dashboard-collect versions do not copy rotation into view, so
    // the renderer reads the UCI option directly as a fallback.
    int rotation = -1;
};

// Minimal UCI parser for the main section:
//   config dashboard 'main'
//       option rotation '90'
//       option aa 'off'
//       option aa_softness '0.5'
//       option min_stroke '0.8'
//       option text_mode 'auto'
void applyLcdUciText(std::string_view text, LcdRenderSettings& settings);

// Missing files are not an error; defaults are kept.
[[nodiscard]] bool loadLcdUciSettings(const std::string& path,
                                      LcdRenderSettings& settings);

}  // namespace panel
