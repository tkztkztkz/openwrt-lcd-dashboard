#include "renderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <vector>

namespace panel {
namespace {

float length(Point p) {
    return std::sqrt(p.x * p.x + p.y * p.y);
}

float distanceToSegment(Point p, Point a, Point b) {
    const float vx = b.x - a.x;
    const float vy = b.y - a.y;
    const float wx = p.x - a.x;
    const float wy = p.y - a.y;
    const float lengthSquared = vx * vx + vy * vy;
    const float t = lengthSquared > 0.0F
                        ? std::clamp((wx * vx + wy * vy) / lengthSquared, 0.0F, 1.0F)
                        : 0.0F;
    const Point closest{a.x + t * vx, a.y + t * vy};
    return length(Point{p.x - closest.x, p.y - closest.y});
}

float signedDistanceToRoundedRect(Point p, Rect rect, float radius) {
    const Point center = rect.center();
    const Point half{rect.width / 2.0F, rect.height / 2.0F};
    const float qx = std::abs(p.x - center.x) - half.x + radius;
    const float qy = std::abs(p.y - center.y) - half.y + radius;
    const float outside = length(Point{std::max(qx, 0.0F), std::max(qy, 0.0F)});
    return outside + std::min(std::max(qx, qy), 0.0F) - radius;
}

Rect expanded(Rect rect, float amount) {
    return {rect.x - amount, rect.y - amount, rect.width + amount * 2.0F,
            rect.height + amount * 2.0F};
}

Rect mappedRect(const Viewport& viewport, Rect rect) {
    const Point topLeft = viewport.map({rect.x, rect.y});
    return {topLeft.x, topLeft.y, viewport.mapLength(rect.width), viewport.mapLength(rect.height)};
}

}  // namespace

Viewport Viewport::fitSquare(float designSize, int width, int height) {
    const float scale =
        std::min(static_cast<float>(width), static_cast<float>(height)) / designSize;
    return {
        scale,
        (static_cast<float>(width) - designSize * scale) / 2.0F,
        (static_cast<float>(height) - designSize * scale) / 2.0F,
    };
}

Renderer::Renderer(Canvas& canvas, Viewport viewport, RenderOptions options)
    : canvas_(canvas), viewport_(viewport), options_(options) {}

void Renderer::drawOnePixelLine(Point mappedA, Point mappedB, Color color) {
    int x0 = static_cast<int>(std::floor(mappedA.x));
    int y0 = static_cast<int>(std::floor(mappedA.y));
    const int x1 = static_cast<int>(std::floor(mappedB.x));
    const int y1 = static_cast<int>(std::floor(mappedB.y));

    const int dx = std::abs(x1 - x0);
    const int sx = x0 < x1 ? 1 : -1;
    const int dy = -std::abs(y1 - y0);
    const int sy = y0 < y1 ? 1 : -1;
    int error = dx + dy;

    while (true) {
        canvas_.blendPixel(x0, y0, color, 1.0F);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        const int doubledError = 2 * error;
        if (doubledError >= dy) {
            error += dy;
            x0 += sx;
        }
        if (doubledError <= dx) {
            error += dx;
            y0 += sy;
        }
    }
}

void Renderer::fillPixelRun(int designX, int designY, int length, Color color) {
    if (length <= 0) {
        return;
    }

    const Point topLeft = viewport_.map(
        {static_cast<float>(designX), static_cast<float>(designY)});
    const Point bottomRight = viewport_.map(
        {static_cast<float>(designX + length), static_cast<float>(designY + 1)});
    const int x0 = static_cast<int>(std::lround(topLeft.x));
    const int y0 = static_cast<int>(std::lround(topLeft.y));
    const int x1 = static_cast<int>(std::lround(bottomRight.x));
    const int y1 = static_cast<int>(std::lround(bottomRight.y));

    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            canvas_.blendPixel(x, y, color, 1.0F);
        }
    }
}

void Renderer::fillRect(Rect rect, Color color) {
    fillRoundedRect(rect, 0.0F, color);
}

void Renderer::fillRoundedRect(Rect rect, float radius, Color color) {
    if (rect.width <= 0.0F || rect.height <= 0.0F) {
        return;
    }

    const float safeRadius = std::clamp(radius, 0.0F, std::min(rect.width, rect.height) / 2.0F);
    const Rect pixelRect = mappedRect(viewport_, rect);
    const float pixelRadius = viewport_.mapLength(safeRadius);

    rasterize(expanded(pixelRect, 1.5F), color,
              [this, pixelRect, pixelRadius](float x, float y) {
                  return edgeCoverage(
                      signedDistanceToRoundedRect({x, y}, pixelRect, pixelRadius));
              });
}

void Renderer::strokeRoundedRect(Rect rect, float radius, float width, Color color) {
    if (rect.width <= 0.0F || rect.height <= 0.0F || width <= 0.0F) {
        return;
    }

    const float safeRadius = std::clamp(radius, 0.0F, std::min(rect.width, rect.height) / 2.0F);
    const Rect pixelRect = mappedRect(viewport_, rect);
    const float pixelRadius = viewport_.mapLength(safeRadius);
    const float halfWidth = effectiveStrokeWidth(width) / 2.0F;

    rasterize(expanded(pixelRect, halfWidth + 1.5F), color,
              [this, pixelRect, pixelRadius, halfWidth](float x, float y) {
                  const float distance =
                      std::abs(signedDistanceToRoundedRect({x, y}, pixelRect, pixelRadius)) -
                      halfWidth;
                  return edgeCoverage(distance);
              });
}

void Renderer::line(Point a, Point b, float width, Color color) {
    if (width <= 0.0F) {
        return;
    }

    const Point pa = viewport_.map(a);
    const Point pb = viewport_.map(b);
    if (useOnePixelLine(width)) {
        drawOnePixelLine(pa, pb, color);
        return;
    }

    const float halfWidth = effectiveStrokeWidth(width) / 2.0F;
    const Rect bounds{
        std::min(pa.x, pb.x) - halfWidth - 1.5F,
        std::min(pa.y, pb.y) - halfWidth - 1.5F,
        std::abs(pb.x - pa.x) + halfWidth * 2.0F + 3.0F,
        std::abs(pb.y - pa.y) + halfWidth * 2.0F + 3.0F,
    };

    rasterize(bounds, color, [this, pa, pb, halfWidth](float x, float y) {
        return edgeCoverage(distanceToSegment({x, y}, pa, pb) - halfWidth);
    });
}

void Renderer::polyline(std::span<const Point> points, float width, Color color, bool closed) {
    if (points.empty() || width <= 0.0F) {
        return;
    }

    std::vector<Point> mapped;
    mapped.reserve(points.size());
    for (const Point point : points) {
        mapped.push_back(viewport_.map(point));
    }

    if (mapped.size() == 1U) {
        fillCircle(points.front(), width / 2.0F, color);
        return;
    }

    if (useOnePixelLine(width)) {
        const std::size_t segmentCount = closed ? mapped.size() : mapped.size() - 1U;
        for (std::size_t i = 0; i < segmentCount; ++i) {
            drawOnePixelLine(mapped[i], mapped[(i + 1U) % mapped.size()], color);
        }
        return;
    }

    const float halfWidth = effectiveStrokeWidth(width) / 2.0F;
    float minX = std::numeric_limits<float>::max();
    float minY = std::numeric_limits<float>::max();
    float maxX = std::numeric_limits<float>::lowest();
    float maxY = std::numeric_limits<float>::lowest();
    for (const Point point : mapped) {
        minX = std::min(minX, point.x);
        minY = std::min(minY, point.y);
        maxX = std::max(maxX, point.x);
        maxY = std::max(maxY, point.y);
    }
    const Rect bounds{minX - halfWidth - 1.5F, minY - halfWidth - 1.5F,
                      maxX - minX + halfWidth * 2.0F + 3.0F,
                      maxY - minY + halfWidth * 2.0F + 3.0F};

    rasterize(bounds, color, [this, &mapped, halfWidth, closed](float x, float y) {
        float closest = std::numeric_limits<float>::max();
        const std::size_t segmentCount = closed ? mapped.size() : mapped.size() - 1U;
        for (std::size_t i = 0; i < segmentCount; ++i) {
            const Point& a = mapped[i];
            const Point& b = mapped[(i + 1U) % mapped.size()];
            closest = std::min(closest, distanceToSegment({x, y}, a, b));
        }
        return edgeCoverage(closest - halfWidth);
    });
}

void Renderer::fillCircle(Point center, float radius, Color color) {
    if (radius <= 0.0F) {
        return;
    }

    const Point mappedCenter = viewport_.map(center);
    const float mappedRadius = viewport_.mapLength(radius);
    const Rect bounds{mappedCenter.x - mappedRadius - 1.5F, mappedCenter.y - mappedRadius - 1.5F,
                      mappedRadius * 2.0F + 3.0F, mappedRadius * 2.0F + 3.0F};

    rasterize(bounds, color, [this, mappedCenter, mappedRadius](float x, float y) {
        const float distance =
            length(Point{x - mappedCenter.x, y - mappedCenter.y}) - mappedRadius;
        return edgeCoverage(distance);
    });
}

void Renderer::strokeCircle(Point center, float radius, float width, Color color) {
    if (radius <= 0.0F || width <= 0.0F) {
        return;
    }

    const Point mappedCenter = viewport_.map(center);
    const float mappedRadius = viewport_.mapLength(radius);
    const float halfWidth = effectiveStrokeWidth(width) / 2.0F;
    const float outer = mappedRadius + halfWidth;
    const Rect bounds{mappedCenter.x - outer - 1.5F, mappedCenter.y - outer - 1.5F,
                      outer * 2.0F + 3.0F, outer * 2.0F + 3.0F};

    rasterize(bounds, color, [this, mappedCenter, mappedRadius, halfWidth](float x, float y) {
        const float distance =
            std::abs(length(Point{x - mappedCenter.x, y - mappedCenter.y}) - mappedRadius) -
            halfWidth;
        return edgeCoverage(distance);
    });
}

void Renderer::radialGlow(Point center, float radius, float intensity, Color color) {
    if (radius <= 0.0F || intensity <= 0.0F) {
        return;
    }

    const Point mappedCenter = viewport_.map(center);
    const float mappedRadius = viewport_.mapLength(radius);
    const Rect bounds{mappedCenter.x - mappedRadius, mappedCenter.y - mappedRadius,
                      mappedRadius * 2.0F, mappedRadius * 2.0F};

    rasterize(
        bounds, color,
        [mappedCenter, mappedRadius, intensity](float x, float y) {
            const float t =
                length(Point{x - mappedCenter.x, y - mappedCenter.y}) / mappedRadius;
            if (t >= 1.0F) {
                return 0.0F;
            }
            const float falloff = 1.0F - t;
            return std::clamp(intensity, 0.0F, 1.0F) * falloff * falloff;
        });
}

}  // namespace panel
