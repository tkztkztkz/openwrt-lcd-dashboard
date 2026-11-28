#include "lcd_dashboard.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "font.hpp"

namespace panel {
namespace {

constexpr float kDesignSize = 128.0F;
constexpr float kMargin = 8.0F;
constexpr float kRight = 120.0F;
constexpr float kContentWidth = kRight - kMargin;
constexpr float kHeaderBottom = 22.0F;
constexpr float kFooterTop = 106.0F;
constexpr float kPi = 3.14159265358979323846F;

// Palette taken from badge_image.svg.  The stock UCI colour keys are ignored on
// purpose: the LCD should keep the badge_image.svg tone even when the OpenWrt
// default theme (#3fb34f / #1e6fe0) is still present in /var/run/.../view.
constexpr Color kBgTop = Color::rgb(0x152832);
constexpr Color kBgBottom = Color::rgb(0x0B141B);
constexpr Color kText = Color::rgb(0xF3F4F6);
constexpr Color kTextSoft = Color::rgb(0xDAE8ED);
constexpr Color kMuted = Color::rgb(0x8CA0AA);
constexpr Color kLine = Color::rgb(0x52626C);
constexpr Color kGreen = Color::rgb(0x78D8A2);
constexpr Color kBlue = Color::rgb(0x78CAFF);
constexpr Color kRed = Color::rgb(0xF08B84);
constexpr Color kAmber = Color::rgb(0xF3C677);
constexpr Color kBarOff = Color::rgb(0x52626C);

bool simPresent(const LcdState& state) {
    return !state.sim.empty() && state.sim != "absent" && state.sim != "none";
}

bool serviceAvailable(const LcdState& state) {
    return simPresent(state) && state.signal >= 0;
}

int clampSignal(int value) {
    return std::clamp(value, 0, 4);
}

int clampPercent(int value) {
    return std::clamp(value, 0, 100);
}

std::string upperCase(std::string_view text) {
    std::string out(text);
    for (char& character : out) {
        if (character >= 'a' && character <= 'z') {
            character = static_cast<char>(character - 'a' + 'A');
        }
    }
    return out;
}

void drawSignalBars(Renderer& renderer, int level) {
    constexpr int count = 4;
    constexpr float width = 3.0F;
    constexpr float gap = 1.6F;
    constexpr float heights[count] = {4.5F, 7.0F, 9.5F, 12.0F};
    constexpr float baseline = 18.8F;
    const float total = count * width + (count - 1) * gap;
    const float startX = kRight - total;
    const int active = clampSignal(level);

    for (int i = 0; i < count; ++i) {
        renderer.fillRoundedRect(
            {startX + static_cast<float>(i) * (width + gap), baseline - heights[i], width,
             heights[i]},
            0.8F, i < active ? kGreen : kBarOff);
    }
}

void drawArc(Renderer& renderer, Point center, float radius, float startDegrees,
             float endDegrees, float width, Color color) {
    constexpr int segments = 14;
    std::vector<Point> points;
    points.reserve(segments + 1);
    for (int i = 0; i <= segments; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(segments);
        const float angle = (startDegrees + (endDegrees - startDegrees) * t) * kPi / 180.0F;
        points.push_back({center.x + std::cos(angle) * radius, center.y + std::sin(angle) * radius});
    }
    renderer.polyline(points, width, color);
}

void drawWifiIcon(Renderer& renderer, Color color) {
    constexpr Point center{15.0F, 72.0F};
    drawArc(renderer, center, 9.0F, 212.0F, 328.0F, 1.05F, color);
    drawArc(renderer, center, 6.0F, 212.0F, 328.0F, 1.05F, color);
    drawArc(renderer, center, 3.0F, 212.0F, 328.0F, 1.05F, color);
    renderer.fillCircle({center.x, center.y - 1.0F}, 1.25F, color);
}

void drawArrow(Renderer& renderer, float x, float y, bool up, Color color) {
    if (up) {
        renderer.line({x, y + 9.0F}, {x, y + 2.0F}, 1.2F, color);
        renderer.line({x - 4.0F, y + 6.0F}, {x, y + 2.0F}, 1.2F, color);
        renderer.line({x + 4.0F, y + 6.0F}, {x, y + 2.0F}, 1.2F, color);
    } else {
        renderer.line({x, y + 1.0F}, {x, y + 8.0F}, 1.2F, color);
        renderer.line({x - 4.0F, y + 4.0F}, {x, y + 8.0F}, 1.2F, color);
        renderer.line({x + 4.0F, y + 4.0F}, {x, y + 8.0F}, 1.2F, color);
    }
}

void drawBattery(Renderer& renderer, const LcdState& state) {
    const int percent = clampPercent(state.battery);
    const bool low = percent <= 20;
    const Color fill = state.charging ? kBlue : (low ? kRed : kGreen);
    const Color outline = state.charging ? kBlue : (low ? kRed : kGreen);

    constexpr Rect body{kMargin, 96.0F, 22.0F, 10.0F};
    renderer.strokeRoundedRect(body, 2.0F, 0.9F, outline);
    renderer.fillRoundedRect({body.right() + 0.2F, body.y + 3.0F, 1.8F, 4.0F}, 0.6F, outline);

    constexpr float padding = 2.0F;
    const float innerWidth = body.width - padding * 2.0F;
    const float fillWidth = innerWidth * static_cast<float>(percent) / 100.0F;
    if (fillWidth > 0.0F) {
        renderer.fillRoundedRect(
            {body.x + padding, body.y + padding, fillWidth, body.height - padding * 2.0F}, 0.8F,
            fill);
    }

    if (state.charging) {
        const std::vector<Point> bolt{
            {19.0F, 97.0F}, {16.0F, 101.0F}, {19.0F, 101.0F}, {17.0F, 105.0F}};
        // Warm amber matches the label accent used for WEAK SIGNAL /
        // NOTIFICATION and stands out against the blue charging battery.
        renderer.polyline(bolt, 1.5F, kAmber);
    }

    std::string value = std::to_string(percent) + "%";
    if (state.charging) {
        value += " CHG";
    } else if (low) {
        value += " LOW";
    }

    TextStyle style;
    style.capHeight = 6.3F;
    style.strokeWidth = 0.9F;
    style.tracking = 0.1F;
    style.color = fill;
    drawText(renderer, value, {36.0F, 103.5F}, style);
}

std::string sourceValue(const LcdState& state, std::string_view source) {
    if (source == "ssid") {
        return state.ssid.empty() ? "--" : state.ssid;
    }
    if (source == "key") {
        return state.key.empty() ? "--" : state.key;
    }
    if (source == "ip") {
        return state.ip.empty() ? "--" : state.ip;
    }
    if (source == "operator") {
        return state.operatorName.empty() ? "--" : state.operatorName;
    }
    if (source == "custom1") {
        return state.custom1.empty() ? "--" : state.custom1;
    }
    if (source == "custom2") {
        return state.custom2.empty() ? "--" : state.custom2;
    }
    if (source == "sim") {
        return state.sim;
    }
    if (source == "wifi") {
        return state.wifiMode;
    }
    if (source == "battery") {
        return std::to_string(clampPercent(state.battery)) + "%";
    }
    if (source == "signal") {
        return std::to_string(clampSignal(state.signal)) + "/4";
    }
    return {};
}

std::string sourceLabel(std::string_view source) {
    if (source == "ssid") {
        return "SSID";
    }
    if (source == "key") {
        return "KEY";
    }
    if (source == "ip") {
        return "IP";
    }
    if (source == "operator") {
        return "OPER";
    }
    if (source == "custom1") {
        return "TEXT1";
    }
    if (source == "custom2") {
        return "TEXT2";
    }
    if (source == "sim") {
        return "SIM";
    }
    if (source == "wifi") {
        return "WIFI";
    }
    if (source == "battery") {
        return "BATT";
    }
    if (source == "signal") {
        return "SIG";
    }
    return upperCase(source);
}

struct FittedText {
    TextStyle style;
    std::string text;
};

FittedText fitText(std::string_view text, TextStyle style, float maxWidth, TextMode textMode) {
    while (style.capHeight > 5.2F && measureText(text, style, textMode) > maxWidth) {
        style.capHeight -= 0.2F;
    }
    if (measureText(text, style, textMode) <= maxWidth) {
        return {style, std::string(text)};
    }

    std::string shortened(text);
    while (!shortened.empty() && measureText(shortened + "..", style, textMode) > maxWidth) {
        shortened.pop_back();
    }
    if (shortened.empty()) {
        return {style, std::string()};
    }
    return {style, shortened + ".."};
}

void drawFittedText(Renderer& renderer, std::string_view text, Point baseline, float maxWidth,
                    TextStyle style) {
    const FittedText fitted =
        fitText(text, style, maxWidth, renderer.options().textMode);
    if (!fitted.text.empty()) {
        drawText(renderer, fitted.text, baseline, fitted.style);
    }
}

void drawFooterLine(Renderer& renderer, float baseline, std::string_view source,
                    const LcdState& state) {
    if (source.empty() || source == "none") {
        return;
    }
    const std::string label = sourceLabel(source);
    const std::string value = sourceValue(state, source);
    if (label.empty() && value.empty()) {
        return;
    }

    TextStyle labelStyle;
    labelStyle.capHeight = 5.8F;
    labelStyle.strokeWidth = 0.8F;
    labelStyle.tracking = 0.25F;
    labelStyle.color = kMuted;
    if (!label.empty()) {
        drawText(renderer, label, {kMargin, baseline}, labelStyle);
    }

    TextStyle valueStyle;
    valueStyle.capHeight = 6.6F;
    valueStyle.strokeWidth = 0.95F;
    valueStyle.tracking = 0.1F;
    valueStyle.color = kTextSoft;
    const float valueX = label.empty() ? kMargin : 34.0F;
    drawFittedText(renderer, value, {valueX, baseline}, kRight - valueX, valueStyle);
}

void rule(Renderer& renderer, float y) {
    renderer.line({kMargin, y}, {kRight, y}, 0.7F, kLine);
}

std::vector<std::string> greedyWrap(std::string_view text, const TextStyle& style,
                                    float maxWidth, TextMode textMode) {
    std::vector<std::string> lines;
    std::string current;
    std::size_t position = 0;

    const auto appendWord = [&lines, &current, &style, maxWidth,
                             textMode](std::string_view word) {
        std::string candidate = current;
        if (!candidate.empty()) {
            candidate += ' ';
        }
        candidate += word;
        if (current.empty() || measureText(candidate, style, textMode) <= maxWidth) {
            current = candidate;
            return;
        }
        lines.push_back(current);
        current = std::string(word);
    };

    while (position < text.size()) {
        while (position < text.size() && text[position] == ' ') {
            ++position;
        }
        if (position >= text.size()) {
            break;
        }
        const std::size_t end = text.find(' ', position);
        std::string_view word = text.substr(
            position, end == std::string_view::npos ? text.size() - position : end - position);

        if (measureText(word, style, textMode) <= maxWidth) {
            appendWord(word);
        } else {
            // Hard-break a very long SSID / custom string.
            std::string piece;
            for (const char character : word) {
                std::string candidate = piece;
                candidate += character;
                if (measureText(candidate, style, textMode) > maxWidth && !piece.empty()) {
                    appendWord(piece);
                    piece.assign(1U, character);
                } else {
                    piece = std::move(candidate);
                }
            }
            if (!piece.empty()) {
                appendWord(piece);
            }
        }

        if (end == std::string_view::npos) {
            break;
        }
        position = end + 1U;
    }

    if (!current.empty()) {
        lines.push_back(current);
    }
    return lines;
}

std::vector<std::string> fitWrappedLines(std::string_view text, TextStyle& style,
                                         float maxWidth, int maxLines, TextMode textMode) {
    // Prefer a single line when it can still be read; a two-line wrap of a
    // short SMS text tends to split in awkward places like "(2 / unread)".
    for (float capHeight = style.capHeight; capHeight >= 7.0F; capHeight -= 0.25F) {
        TextStyle candidate = style;
        candidate.capHeight = capHeight;
        std::vector<std::string> lines = greedyWrap(text, candidate, maxWidth, textMode);
        if (lines.size() <= 1U) {
            style = candidate;
            return lines;
        }
    }

    for (float capHeight = style.capHeight; capHeight >= 5.8F; capHeight -= 0.25F) {
        TextStyle candidate = style;
        candidate.capHeight = capHeight;
        std::vector<std::string> lines = greedyWrap(text, candidate, maxWidth, textMode);
        if (static_cast<int>(lines.size()) <= maxLines) {
            style = candidate;
            return lines;
        }
    }

    TextStyle candidate = style;
    candidate.capHeight = 5.8F;
    std::vector<std::string> lines = greedyWrap(text, candidate, maxWidth, textMode);
    if (static_cast<int>(lines.size()) > maxLines) {
        lines.resize(static_cast<std::size_t>(maxLines));
        std::string& last = lines.back();
        while (!last.empty() &&
               measureText(last + "..", candidate, textMode) > maxWidth) {
            last.pop_back();
        }
        last += "..";
    }
    style = candidate;
    return lines;
}

}  // namespace

std::string formatBytesCompact(std::uint64_t bytes) {
    char buffer[32];
    if (bytes >= 1'000'000'000ULL) {
        std::snprintf(buffer, sizeof(buffer), "%.1fG",
                      static_cast<double>(bytes) / 1'000'000'000.0);
    } else if (bytes >= 1'000'000ULL) {
        std::snprintf(buffer, sizeof(buffer), "%.0fM",
                      static_cast<double>(bytes) / 1'000'000.0);
    } else if (bytes >= 1'000ULL) {
        std::snprintf(buffer, sizeof(buffer), "%.0fK",
                      static_cast<double>(bytes) / 1'000.0);
    } else {
        std::snprintf(buffer, sizeof(buffer), "%lluB",
                      static_cast<unsigned long long>(bytes));
    }
    return buffer;
}

std::string formatClientsShort(int clients) {
    const int safe = std::max(clients, 0);
    char buffer[24];
    std::snprintf(buffer, sizeof(buffer), "%d %s", safe, safe == 1 ? "client" : "clients");
    return buffer;
}

Canvas rotateForPanel(const Canvas& source, int rotation) {
    const int size = std::min(source.width(), source.height());
    Canvas output(size, size);
    output.clear(Color::rgb(0x000000));

    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            int px = x;
            int py = y;
            switch (rotation) {
                case 90:
                    px = size - 1 - y;
                    py = x;
                    break;
                case 180:
                    px = size - 1 - x;
                    py = size - 1 - y;
                    break;
                case 270:
                    px = y;
                    py = size - 1 - x;
                    break;
                default:
                    break;
            }
            output.blendPixel(px, py, source.pixel(x, y), 1.0F);
        }
    }
    return output;
}

Canvas renderLcdDashboard(const LcdState& state, const LcdView& view, int width, int height,
                          const RenderOptions& renderOptions) {
    Canvas canvas(width, height);
    Renderer renderer(canvas, Viewport::fitSquare(kDesignSize, width, height), renderOptions);

    const bool service = serviceAvailable(state);

    // Background: the SVG's dark navy panel with a very soft green/blue glow.
    canvas.fillVerticalGradient(kBgTop, kBgBottom);
    renderer.radialGlow({14.0F, -12.0F}, 88.0F, 0.06F, kGreen);
    renderer.radialGlow({126.0F, 6.0F}, 66.0F, 0.05F, kBlue);

    // Header: no coloured band.  The SVG uses the same dark panel, a light
    // title, green signal bars and a thin #52626c divider.
    TextStyle brand;
    brand.capHeight = 8.4F;
    brand.strokeWidth = 1.1F;
    brand.tracking = 0.2F;
    brand.color = kText;
    // The header keeps the vector face even if a long hostname has to shrink.
    brand.mode = TextMode::Vector;
    const std::string hostname = state.hostname.empty() ? std::string("Router")
                                                        : state.hostname;
    drawFittedText(renderer, hostname, {kMargin, 16.0F}, 90.0F, brand);
    drawSignalBars(renderer, service ? state.signal : -1);
    renderer.line({kMargin, kHeaderBottom}, {kRight, kHeaderBottom}, 0.8F, kLine);

    // Operator + SIM/service state.
    const std::string operatorName =
        state.operatorName.empty() ? std::string("NO SIM") : state.operatorName;
    TextStyle operatorStyle;
    operatorStyle.capHeight = 12.0F;
    operatorStyle.strokeWidth = 1.25F;
    operatorStyle.tracking = 0.1F;
    operatorStyle.color = service ? kGreen : kRed;
    // SIM/operator line is the last vector row; everything below it uses the
    // bitmap face so the dense status, traffic and footer rows stay legible.
    operatorStyle.mode = TextMode::Vector;
    drawFittedText(renderer, operatorName, {kMargin, 39.0F}, kContentWidth, operatorStyle);

    const Color statusColor = state.callActive || !service ? kRed : kGreen;
    std::string status;
    if (state.callActive) {
        status = "INCOMING CALL";
    } else if (!simPresent(state)) {
        status = "NO SIM";
    } else if (!service) {
        status = "NO SERVICE";
    } else {
        status = "SIM READY";
    }

    renderer.fillCircle({9.0F, 50.0F}, 2.0F, statusColor);
    TextStyle statusStyle;
    statusStyle.capHeight = 6.5F;
    statusStyle.strokeWidth = 0.9F;
    statusStyle.tracking = 0.2F;
    statusStyle.color = service ? kTextSoft : kRed;
    drawText(renderer, status, {15.0F, 53.0F}, statusStyle);

    std::string statusRight;
    Color statusRightColor = kMuted;
    if (service) {
        statusRight = std::to_string(clampSignal(state.signal)) + "/4";
    } else if (!simPresent(state)) {
        // "NO SIM" is already on the left; pair it with the missing signal.
        statusRight = "NO SIGNAL";
        statusRightColor = kRed;
    }
    // A present SIM with no usable measurement shows "NO SERVICE" on the left;
    // leave the right half empty instead of repeating "NO SIGNAL".
    TextStyle rightStyle = statusStyle;
    rightStyle.align = TextAlign::Right;
    rightStyle.color = statusRightColor;
    drawText(renderer, statusRight, {kRight, 53.0F}, rightStyle);

    rule(renderer, 58.0F);

    // Wi-Fi row.  The SVG renders this line in #78caff.
    const bool wifiOn = state.wifiMode != "none" && !state.wifiMode.empty();
    drawWifiIcon(renderer, wifiOn ? kBlue : kMuted);

    std::string wifiLabel = "WiFi OFF";
    if (state.wifiMode == "AP" || state.wifiMode == "ap") {
        wifiLabel = "WiFi AP";
    } else if (state.wifiMode == "station" || state.wifiMode == "STA" ||
               state.wifiMode == "managed") {
        wifiLabel = "WiFi STA";
    } else if (wifiOn) {
        wifiLabel = "WiFi " + upperCase(state.wifiMode);
    }

    TextStyle rowStyle;
    rowStyle.capHeight = 6.4F;
    rowStyle.strokeWidth = 0.9F;
    rowStyle.tracking = 0.12F;
    rowStyle.color = wifiOn ? kBlue : kMuted;
    // The bitmap face is monospaced at 5 px per character, so give the right
    // hand "N clients" text enough room without touching the mode label.
    drawFittedText(renderer, wifiLabel, {26.0F, 72.0F}, 40.0F, rowStyle);

    TextStyle valueStyle = rowStyle;
    valueStyle.align = TextAlign::Right;
    valueStyle.color = state.clients > 0 ? kTextSoft : kMuted;
    drawFittedText(renderer, formatClientsShort(state.clients), {kRight, 72.0F}, 54.0F,
                   valueStyle);

    // Traffic row: the collector only provides byte counters, so show totals
    // since boot and use the arrows for live activity.
    drawArrow(renderer, 12.0F, 79.0F, false, state.rxActive ? kBlue : kMuted);
    TextStyle labelStyle;
    labelStyle.capHeight = 6.0F;
    labelStyle.strokeWidth = 0.8F;
    labelStyle.tracking = 0.28F;
    labelStyle.color = kMuted;
    drawText(renderer, "DL", {20.0F, 87.0F}, labelStyle);

    TextStyle trafficValue;
    trafficValue.capHeight = 6.8F;
    trafficValue.strokeWidth = 0.95F;
    trafficValue.tracking = 0.1F;
    trafficValue.color = kTextSoft;
    trafficValue.align = TextAlign::Right;
    drawText(renderer, formatBytesCompact(state.rx), {61.0F, 87.0F}, trafficValue);

    drawArrow(renderer, 72.0F, 79.0F, true, state.txActive ? kGreen : kMuted);
    drawText(renderer, "UL", {80.0F, 87.0F}, labelStyle);
    drawText(renderer, formatBytesCompact(state.tx), {kRight, 87.0F}, trafficValue);

    rule(renderer, 93.0F);

    // Battery + notification badge.
    drawBattery(renderer, state);

    std::string badge;
    Color badgeColor = kMuted;
    if (state.callActive) {
        badge = "CALL";
        badgeColor = kRed;
    } else if (state.smsUnread > 0) {
        badge = "SMS " + std::to_string(state.smsUnread);
        badgeColor = kGreen;
    } else if (state.missedCalls > 0) {
        badge = "MISS " + std::to_string(state.missedCalls);
        badgeColor = kRed;
    } else if (!state.custom1.empty()) {
        badge = state.custom1;
        badgeColor = kMuted;
    }

    if (!badge.empty()) {
        TextStyle badgeStyle;
        badgeStyle.capHeight = 6.4F;
        badgeStyle.strokeWidth = 0.9F;
        badgeStyle.tracking = 0.15F;
        badgeStyle.color = badgeColor;
        badgeStyle.align = TextAlign::Right;
        drawFittedText(renderer, badge, {kRight, 103.5F}, 54.0F, badgeStyle);
    }

    // Footer: two configurable lines on the same dark panel.  Defaults are SSID
    // and IP; the stock LuCI config's bottom2=key still shows the WiFi key.
    renderer.line({kMargin, kFooterTop}, {kRight, kFooterTop}, 0.8F, kLine);
    drawFooterLine(renderer, 114.0F,
                   view.bottom1.empty() ? "ssid" : view.bottom1, state);
    drawFooterLine(renderer, 124.0F,
                   view.bottom2.empty() ? "ip" : view.bottom2, state);

    return canvas;
}

void drawLcdNotification(Canvas& canvas, const LcdView& view,
                         const LcdNotification& notification,
                         const RenderOptions& renderOptions) {
    (void)view;
    if (!notification.active) {
        return;
    }

    for (int y = 0; y < canvas.height(); ++y) {
        for (int x = 0; x < canvas.width(); ++x) {
            canvas.blendPixel(x, y, Color::rgb(0x000000), 0.68F);
        }
    }

    Renderer renderer(canvas, Viewport::fitSquare(kDesignSize, canvas.width(), canvas.height()),
                      renderOptions);

    const bool alert = upperCase(notification.text).find("CALL") != std::string::npos;
    const Color accent = alert ? kRed : kGreen;

    constexpr Rect card{5.0F, 16.0F, 118.0F, 96.0F};
    renderer.fillRoundedRect(card, 9.0F, kBgTop);
    renderer.strokeRoundedRect(card, 9.0F, 1.0F, kLine);
    renderer.fillRoundedRect({7.0F, 18.0F, 114.0F, 2.2F}, 1.1F, accent);

    TextStyle heading;
    heading.capHeight = 6.1F;
    heading.strokeWidth = 0.9F;
    heading.tracking = 0.45F;
    heading.color = kMuted;
    heading.align = TextAlign::Center;
    drawText(renderer, "NOTIFICATION", {64.0F, 37.0F}, heading);

    TextStyle body;
    body.capHeight = 9.5F;
    body.strokeWidth = 1.2F;
    body.tracking = 0.08F;
    body.color = kText;
    body.align = TextAlign::Center;
    const std::vector<std::string> lines =
        fitWrappedLines(notification.text, body, 104.0F, 2,
                        renderer.options().textMode);
    const float lineHeight = body.capHeight * 1.45F;
    const float firstBaseline =
        68.0F - static_cast<float>(lines.size() - 1U) * lineHeight * 0.5F;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        drawText(renderer, lines[i],
                 {64.0F, firstBaseline + static_cast<float>(i) * lineHeight}, body);
    }

    TextStyle footer;
    footer.capHeight = 5.8F;
    footer.strokeWidth = 0.8F;
    footer.tracking = 0.3F;
    footer.color = kMuted;
    footer.align = TextAlign::Center;
    const std::string countdown = "AUTO-HIDE " + std::to_string(notification.secondsLeft) + "s";
    drawText(renderer, countdown, {64.0F, 100.0F}, footer);
}

}  // namespace panel
