#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace panel {

// Values produced by /usr/sbin/lcd-dashboard-collect.  A missing key keeps the
// default below, so a dashboard can still paint before the first collection.
struct LcdState {
    // Empty means "resolve from the running system" (gethostname) on the
    // device, or "Router" for a preview with no explicit value.
    std::string hostname;
    int signal = -1;  // 0..4, -1 when the modem has no usable measurement
    std::string operatorName = "NO SIM";
    std::string sim = "absent";
    int smsUnread = -1;
    int missedCalls = -1;
    bool callActive = false;
    std::string wifiMode = "none";
    int clients = 0;
    std::string ssid = "NONE";
    std::string key = "NONE";
    std::string ip = "NONE";
    int battery = 0;
    bool charging = false;
    bool rxActive = false;
    bool txActive = false;
    std::uint64_t rx = 0;
    std::uint64_t tx = 0;
    std::string custom1;
    std::string custom2;
};

// The subset of /var/run/lcd-dashboard/view that this renderer understands.
// The source-slot keys (top_left, tile1, ...) and the stock colour keys are
// intentionally not used: the replacement has a fixed, information-first
// layout and the palette comes from badge_image.svg.  Rotation and the two
// footer source slots remain configurable.
struct LcdView {
    int rotation = 0;
    // Reuse the stock bottom slots so an existing LuCI configuration can pick
    // what the two footer lines show.  Unknown/none leaves the line blank.
    std::string bottom1 = "ssid";
    std::string bottom2 = "ip";
};

struct LcdNotification {
    bool active = false;
    long secondsLeft = 0;
    std::string text;
};

// Parsers are split from file loading so the preview and the unit tests can use
// exactly the same key=value rules as the on-device path.
void applyLcdViewText(std::string_view text, LcdView& view);
void applyLcdStateText(std::string_view text, LcdState& state);

// Missing files are not an error: defaults are kept and false is returned.
[[nodiscard]] bool loadLcdView(const std::string& path, LcdView& view);
[[nodiscard]] bool loadLcdState(const std::string& path, LcdState& state);
[[nodiscard]] bool loadLcdNotification(const std::string& path, long now,
                                       LcdNotification& notification);

[[nodiscard]] std::string readTextFile(const std::string& path);

}  // namespace panel
