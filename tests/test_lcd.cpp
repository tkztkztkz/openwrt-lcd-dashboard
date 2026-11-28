#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "bmp.hpp"
#include "lcd_config.hpp"
#include "lcd_dashboard.hpp"
#include "lcd_state.hpp"

namespace {

int failures = 0;

void check(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << "\n";
        ++failures;
    }
}

bool differs(const panel::Canvas& a, const panel::Canvas& b) {
    return !std::equal(a.pixels().begin(), a.pixels().end(), b.pixels().begin());
}

std::vector<std::uint8_t> readFile(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(stream),
                                     std::istreambuf_iterator<char>());
}

std::uint32_t readU32(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
    return static_cast<std::uint32_t>(bytes[offset]) |
           (static_cast<std::uint32_t>(bytes[offset + 1U]) << 8U) |
           (static_cast<std::uint32_t>(bytes[offset + 2U]) << 16U) |
           (static_cast<std::uint32_t>(bytes[offset + 3U]) << 24U);
}

std::uint16_t readU16(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
    return static_cast<std::uint16_t>(bytes[offset]) |
           static_cast<std::uint16_t>(static_cast<std::uint16_t>(bytes[offset + 1U]) << 8U);
}

}  // namespace

int main() {
    using namespace panel;

    check(formatBytesCompact(0) == "0B", "formatBytesCompact zero");
    check(formatBytesCompact(999) == "999B", "formatBytesCompact bytes");
    check(formatBytesCompact(340'000) == "340K", "formatBytesCompact kilobytes");
    check(formatBytesCompact(1'200'000) == "1M", "formatBytesCompact megabytes");
    check(formatBytesCompact(1'234'000'000) == "1.2G", "formatBytesCompact gigabytes");
    check(formatClientsShort(1) == "1 client", "formatClientsShort singular");
    check(formatClientsShort(2) == "2 clients", "formatClientsShort plural");

    LcdRenderSettings renderSettings;
    applyLcdUciText(
        "config dashboard 'main'\n"
        "    option rotation '90'\n"
        "    option aa 'off'\n"
        "    option aa_softness '0.35'\n"
        "    option min_stroke '1.2'\n"
        "    option text_mode 'bitmap'\n",
        renderSettings);
    check(renderSettings.rotation == 90, "UCI rotation parsed");
    check(!renderSettings.antiAliasing, "UCI aa parsed");
    check(renderSettings.aaSoftness > 0.34F && renderSettings.aaSoftness < 0.36F,
          "UCI aa_softness parsed");
    check(renderSettings.minStrokeWidth > 1.19F && renderSettings.minStrokeWidth < 1.21F,
          "UCI min_stroke parsed");
    check(renderSettings.textMode == TextMode::Bitmap, "UCI text_mode parsed");

    LcdRenderSettings otherSection;
    applyLcdUciText(
        "config notification 'notification'\n"
        "    option aa 'off'\n"
        "    option aa_softness '2.0'\n",
        otherSection);
    check(otherSection.antiAliasing, "UCI options outside main are ignored");
    check(otherSection.rotation == -1, "UCI rotation outside main is ignored");

    LcdRenderSettings invalidSettings;
    applyLcdUciText(
        "config dashboard 'main'\n"
        "    option rotation '45'\n"
        "    option aa_softness '9.0'\n"
        "    option min_stroke '-1'\n"
        "    option text_mode 'outline'\n",
        invalidSettings);
    check(invalidSettings.rotation == -1, "invalid UCI rotation ignored");

    LcdRenderSettings zeroRotation;
    applyLcdUciText(
        "config dashboard 'main'\n"
        "    option rotation '0'\n",
        zeroRotation);
    check(zeroRotation.rotation == 0, "UCI rotation 0 is distinct from unset");
    check(invalidSettings.aaSoftness > 0.54F && invalidSettings.aaSoftness < 0.56F,
          "invalid UCI aa_softness ignored");
    check(invalidSettings.minStrokeWidth > 0.79F && invalidSettings.minStrokeWidth < 0.81F,
          "invalid UCI min_stroke ignored");
    check(invalidSettings.textMode == TextMode::Auto, "invalid UCI text_mode ignored");

    LcdView view;
    applyLcdViewText(
        "rotation=270\n"
        "color_top_bg=#112233\n"
        "color_bottom_bg=#445566\n"
        "bottom1=ssid\n"
        "bottom2=key\n",
        view);
    check(view.rotation == 270, "view rotation parsed");
    check(view.bottom2 == "key", "footer source parsed");

    applyLcdViewText("rotation=45\ncolor_top_bg=not-a-colour\n", view);
    check(view.rotation == 270, "invalid rotation ignored");

    Canvas orientation(4, 4);
    orientation.clear(Color::rgb(0x000000));
    orientation.blendPixel(0, 0, Color::rgb(0xFF0000), 1.0F);
    orientation.blendPixel(3, 0, Color::rgb(0x00FF00), 1.0F);
    orientation.blendPixel(0, 3, Color::rgb(0x0000FF), 1.0F);
    orientation.blendPixel(3, 3, Color::rgb(0xFFFFFF), 1.0F);

    const Canvas rotated90 = rotateForPanel(orientation, 90);
    check(rotated90.pixel(3, 0).r == 0xFF && rotated90.pixel(3, 0).g == 0x00,
          "rotation 90 maps top-left to top-right");
    check(rotated90.pixel(3, 3).g == 0xFF && rotated90.pixel(3, 3).r == 0x00,
          "rotation 90 maps top-right to bottom-right");
    check(rotated90.pixel(0, 0).b == 0xFF && rotated90.pixel(0, 0).r == 0x00,
          "rotation 90 maps bottom-left to top-left");

    const Canvas rotated180 = rotateForPanel(orientation, 180);
    check(rotated180.pixel(3, 3).r == 0xFF && rotated180.pixel(3, 3).g == 0x00,
          "rotation 180 maps top-left to bottom-right");
    check(rotated180.pixel(0, 0).r == 0xFF && rotated180.pixel(0, 0).g == 0xFF &&
              rotated180.pixel(0, 0).b == 0xFF,
          "rotation 180 maps bottom-right to top-left");

    const Canvas rotated270 = rotateForPanel(orientation, 270);
    check(rotated270.pixel(0, 3).r == 0xFF && rotated270.pixel(0, 3).g == 0x00,
          "rotation 270 maps top-left to bottom-left");
    check(rotated270.pixel(3, 3).b == 0xFF && rotated270.pixel(3, 3).r == 0x00,
          "rotation 270 maps bottom-left to bottom-right");

    LcdState state;
    applyLcdStateText(
        "hostname=Router-Test\n"
        "signal=3\noperator=NTT docomo\nsim=present\nclients=4\n"
        "battery=48\ncharging=1\nrx=1234567890\ntx=345678901\n"
        "rx_active=1\ntx_active=0\nssid=Router-Home\nip=192.168.8.1\n",
        state);
    check(state.hostname == "Router-Test", "hostname parsed");
    check(state.signal == 3 && state.clients == 4, "state integers parsed");
    check(state.sim == "present" && state.charging && state.rxActive && !state.txActive,
          "state booleans parsed");
    check(state.rx == 1234567890ULL && state.tx == 345678901ULL, "state counters parsed");
    check(state.operatorName == "NTT docomo", "state operator parsed");

    const auto canvas = renderLcdDashboard(state, view);
    check(canvas.width() == 128 && canvas.height() == 128, "LCD render size");

    bool hasGreen = false;
    bool hasLight = false;
    for (int y = 0; y < canvas.height(); ++y) {
        for (int x = 0; x < canvas.width(); ++x) {
            const Color pixel = canvas.pixel(x, y);
            if (pixel.g > pixel.r + 30 && pixel.g > pixel.b + 20) {
                hasGreen = true;
            }
            if (pixel.r > 220 && pixel.g > 220 && pixel.b > 220) {
                hasLight = true;
            }
        }
    }
    check(hasGreen, "LCD accent colour present");
    check(hasLight, "LCD text pixels present");

    const Color headerBackground = canvas.pixel(64, 2);
    const Color footerBackground = canvas.pixel(4, 118);
    check(headerBackground.r < 80 && headerBackground.g < 100,
          "header uses the dark SVG panel instead of a green band");
    check(footerBackground.r < 80 && footerBackground.b < 100,
          "footer uses the dark SVG panel instead of a blue band");
    const Color activeBar = canvas.pixel(104, 16);
    check(activeBar.g > activeBar.r + 30 && activeBar.g > activeBar.b + 15,
          "signal bars use the SVG green");

    LcdState renamed = state;
    renamed.hostname = "Router-Long-Hostname";
    const auto renamedCanvas = renderLcdDashboard(renamed, view);
    check(differs(canvas, renamedCanvas), "hostname changes the header");

    LcdState noService = state;
    noService.sim = "absent";
    noService.signal = -1;
    noService.operatorName = "NO SIM";
    const auto noServiceCanvas = renderLcdDashboard(noService, view);
    check(differs(canvas, noServiceCanvas), "no-service changes the LCD dashboard");

    LcdState low = state;
    low.battery = 5;
    low.charging = false;
    const auto lowCanvas = renderLcdDashboard(low, view);
    check(differs(canvas, lowCanvas), "low battery changes the LCD dashboard");

    LcdState charging = state;
    charging.battery = 48;
    charging.charging = true;
    const auto chargingCanvas = renderLcdDashboard(charging, view);
    int amberBoltPixels = 0;
    for (int y = 94; y < 107; ++y) {
        for (int x = 6; x < 34; ++x) {
            const Color pixel = chargingCanvas.pixel(x, y);
            if (pixel.r > 150 && pixel.g > 100 && pixel.b < 160 &&
                pixel.r > pixel.b + 30) {
                ++amberBoltPixels;
            }
        }
    }
    check(amberBoltPixels > 0, "charging bolt uses the amber accent");

    LcdNotification notification;
    notification.active = true;
    notification.secondsLeft = 5;
    notification.text = "New SMS  (2 unread)";
    Canvas withNotification = canvas;
    drawLcdNotification(withNotification, view, notification);
    check(differs(canvas, withNotification), "notification overlay changes the canvas");

    LcdNotification expired;
    expired.active = false;
    Canvas withoutNotification = canvas;
    drawLcdNotification(withoutNotification, view, expired);
    check(!differs(canvas, withoutNotification), "inactive notification is a no-op");

    const auto tempPath =
        std::filesystem::temp_directory_path() / "lcd_dashboard_test.bmp";
    std::string error;
    check(writeBmp(canvas, tempPath.string(), error), "LCD BMP write succeeds: " + error);

    const std::vector<std::uint8_t> bytes = readFile(tempPath);
    check(bytes.size() > 54U, "LCD BMP is non-empty");
    check(bytes[0] == 'B' && bytes[1] == 'M', "LCD BMP magic");
    check(readU32(bytes, 18U) == 128U, "LCD BMP width");
    check(readU32(bytes, 22U) == 128U, "LCD BMP height");
    check(readU16(bytes, 28U) == 24U, "LCD BMP is 24-bit");
    check(readU32(bytes, 2U) == bytes.size(), "LCD BMP file size header");

    const auto large = renderLcdDashboard(state, view, 512, 512);
    check(large.width() == 512 && large.height() == 512, "LCD alternate output size");
    check(large.pixel(256, 256).r + large.pixel(256, 256).g + large.pixel(256, 256).b > 0,
          "LCD alternate size has content");

    LcdState longText = state;
    longText.hostname = "Router-Long-Hostname";
    longText.operatorName = "Telekom Deutschland";
    longText.ssid = "My Extremely Long Network Name";
    longText.ip = "192.168.100.200";
    longText.clients = 999;
    const auto longCanvas = renderLcdDashboard(longText, view);
    check(longCanvas.width() == 128, "long text render does not fail");

    std::error_code ignored;
    std::filesystem::remove(tempPath, ignored);

    if (failures == 0) {
        std::cout << "all LCD tests passed\n";
        return 0;
    }
    std::cerr << failures << " LCD test(s) failed\n";
    return 1;
}
