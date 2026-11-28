#pragma once

#include <span>

#include "canvas.hpp"
#include "geometry.hpp"

namespace panel {

// Chooses between the vector stroke font and the pixel bitmap font.
// Auto uses the bitmap font once a style becomes too small for the vector
// grid to stay balanced (see font.cpp).
enum class TextMode {
    Auto,
    Vector,
    Bitmap,
};

struct Viewport {
    float scale = 1.0F;
    float offsetX = 0.0F;
    float offsetY = 0.0F;

    [[nodiscard]] Point map(Point point) const {
        return {offsetX + point.x * scale, offsetY + point.y * scale};
    }

    [[nodiscard]] float mapLength(float length) const { return length * scale; }

    // Fits a square design space into the target, centred and without distortion.
    [[nodiscard]] static Viewport fitSquare(float designSize, int width, int height);
};

struct RenderOptions {
    bool antiAliasing = true;
    // Width of the edge transition in output pixels. 1.0 is the normal setting.
    // Smaller values look crisper; larger values soften the edges.
    float aaWidth = 1.0F;
    // Strokes thinner than this many output pixels are widened to this value
    // (AA on) or snapped to one-pixel lines for line/polyline geometry (AA off).
    // This is especially useful with anti-aliasing off, where sub-pixel lines
    // otherwise break up or turn into irregular 2-pixel blobs.
    float minStrokeWidth = 0.0F;
    // Auto keeps the vector face at large sizes and switches to the bitmap
    // face at/below the threshold.  Vector/Bitmap force every string.
    TextMode textMode = TextMode::Auto;
};

class Renderer {
public:
    Renderer(Canvas& canvas, Viewport viewport, RenderOptions options = {});

    [[nodiscard]] const Viewport& viewport() const { return viewport_; }
    [[nodiscard]] const RenderOptions& options() const { return options_; }


    void fillRect(Rect rect, Color color);
    // Fills a run of whole design pixels without anti-aliasing.  The bitmap
    // font uses this so its 4 x 7 cells stay hard-edged at 128x128 and scale
    // as clean nearest-neighbour blocks on larger previews.
    void fillPixelRun(int designX, int designY, int length, Color color);
    void fillRoundedRect(Rect rect, float radius, Color color);
    void strokeRoundedRect(Rect rect, float radius, float width, Color color);
    void line(Point a, Point b, float width, Color color);
    void polyline(std::span<const Point> points, float width, Color color, bool closed = false);
    void fillCircle(Point center, float radius, Color color);
    void strokeCircle(Point center, float radius, float width, Color color);
    void radialGlow(Point center, float radius, float intensity, Color color);

private:
    [[nodiscard]] float edgeCoverage(float signedDistance) const {
        if (!options_.antiAliasing) {
            return signedDistance <= 0.0F ? 1.0F : 0.0F;
        }
        const float width = std::max(options_.aaWidth, 0.001F);
        return std::clamp(0.5F - signedDistance / width, 0.0F, 1.0F);
    }

    [[nodiscard]] float effectiveStrokeWidth(float designWidth) const {
        return std::max(viewport_.mapLength(designWidth), options_.minStrokeWidth);
    }

    [[nodiscard]] bool useOnePixelLine(float designWidth) const {
        return !options_.antiAliasing && options_.minStrokeWidth > 0.0F &&
               viewport_.mapLength(designWidth) <= options_.minStrokeWidth + 0.001F;
    }

    void drawOnePixelLine(Point mappedA, Point mappedB, Color color);

    template <typename CoverageFn>
    void rasterize(Rect pixelBounds, Color color, CoverageFn&& coverageAt) {
        const int x0 = std::max(0, static_cast<int>(std::floor(pixelBounds.x)));
        const int y0 = std::max(0, static_cast<int>(std::floor(pixelBounds.y)));
        const int x1 = std::min(canvas_.width() - 1, static_cast<int>(std::ceil(pixelBounds.right())));
        const int y1 = std::min(canvas_.height() - 1, static_cast<int>(std::ceil(pixelBounds.bottom())));

        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                const float px = static_cast<float>(x) + 0.5F;
                const float py = static_cast<float>(y) + 0.5F;
                const float coverage = clamp01(coverageAt(px, py));
                canvas_.blendPixel(x, y, color, coverage);
            }
        }
    }

    Canvas& canvas_;
    Viewport viewport_;
    RenderOptions options_;
};

}  // namespace panel
