#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "canvas.hpp"
#include "lcd_state.hpp"
#include "renderer.hpp"

namespace panel {

// New information-first dashboard laid out in a 128 x 128 design space.  It
// keeps the same colour and rotation inputs as the stock lcd-dashboard but uses
// the collector's full state file.
[[nodiscard]] Canvas renderLcdDashboard(const LcdState& state, const LcdView& view,
                                        int width = 128, int height = 128,
                                        const RenderOptions& renderOptions = {});

// Draws a notification card over an already rendered dashboard.
void drawLcdNotification(Canvas& canvas, const LcdView& view,
                         const LcdNotification& notification,
                         const RenderOptions& renderOptions = RenderOptions{true, 0.55F, 0.8F});

// Applies the same 0/90/180/270 panel mapping as the stock lcd-dashboard.
// The design is square, so a square source canvas is expected.
[[nodiscard]] Canvas rotateForPanel(const Canvas& source, int rotation);

[[nodiscard]] std::string formatBytesCompact(std::uint64_t bytes);
[[nodiscard]] std::string formatClientsShort(int clients);

}  // namespace panel
