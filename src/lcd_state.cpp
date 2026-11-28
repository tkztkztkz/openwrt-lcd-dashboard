#include "lcd_state.hpp"

#include <cerrno>
#include <cstdio>
#include <cstdlib>

namespace panel {
namespace {

std::string_view trim(std::string_view value) {
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t' ||
                              value.front() == '\r' || value.front() == '\n')) {
        value.remove_prefix(1U);
    }
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t' ||
                              value.back() == '\r' || value.back() == '\n')) {
        value.remove_suffix(1U);
    }
    return value;
}

int parseInt(std::string_view text, int fallback) {
    const std::string copy(text);
    char* end = nullptr;
    errno = 0;
    const long value = std::strtol(copy.c_str(), &end, 10);
    if (errno != 0 || end == copy.c_str() || *end != '\0') {
        return fallback;
    }
    return static_cast<int>(value);
}

std::uint64_t parseU64(std::string_view text, std::uint64_t fallback) {
    const std::string copy(text);
    char* end = nullptr;
    errno = 0;
    const unsigned long long value = std::strtoull(copy.c_str(), &end, 10);
    if (errno != 0 || end == copy.c_str() || *end != '\0') {
        return fallback;
    }
    return static_cast<std::uint64_t>(value);
}

bool parseBool(std::string_view text, bool fallback) {
    if (text == "1" || text == "true" || text == "yes" || text == "on") {
        return true;
    }
    if (text == "0" || text == "false" || text == "no" || text == "off") {
        return false;
    }
    return fallback;
}

template <typename Callback>
void forEachKeyValue(std::string_view text, Callback&& callback) {
    std::size_t position = 0;
    while (position < text.size()) {
        const std::size_t end = text.find('\n', position);
        std::string_view line = text.substr(
            position, end == std::string_view::npos ? text.size() - position : end - position);
        line = trim(line);
        if (!line.empty() && line.front() != '#') {
            const std::size_t equals = line.find('=');
            if (equals != std::string_view::npos) {
                const std::string_view key = trim(line.substr(0U, equals));
                const std::string_view value = trim(line.substr(equals + 1U));
                callback(key, value);
            }
        }
        if (end == std::string_view::npos) {
            break;
        }
        position = end + 1U;
    }
}

std::string sanitiseAscii(std::string_view value) {
    std::string out;
    out.reserve(value.size());
    for (const char character : value) {
        const unsigned char code = static_cast<unsigned char>(character);
        out.push_back(code >= 0x20U && code < 0x7FU ? character : '?');
    }
    return out;
}

bool isRotation(int value) {
    return value == 0 || value == 90 || value == 180 || value == 270;
}

}  // namespace

std::string readTextFile(const std::string& path) {
    std::FILE* file = std::fopen(path.c_str(), "rb");
    if (file == nullptr) {
        return {};
    }

    std::string text;
    char buffer[4096];
    while (true) {
        const std::size_t count = std::fread(buffer, 1U, sizeof(buffer), file);
        if (count == 0U) {
            break;
        }
        text.append(buffer, count);
    }
    std::fclose(file);
    return text;
}

void applyLcdViewText(std::string_view text, LcdView& view) {
    forEachKeyValue(text, [&view](std::string_view key, std::string_view value) {
        if (key == "rotation") {
            const int rotation = parseInt(value, view.rotation);
            if (isRotation(rotation)) {
                view.rotation = rotation;
            }
        } else if (key == "bottom1") {
            view.bottom1 = sanitiseAscii(value);
        } else if (key == "bottom2") {
            view.bottom2 = sanitiseAscii(value);
        }
    });
}

void applyLcdStateText(std::string_view text, LcdState& state) {
    forEachKeyValue(text, [&state](std::string_view key, std::string_view value) {
        if (key == "hostname") {
            state.hostname = sanitiseAscii(value);
        } else if (key == "signal") {
            state.signal = parseInt(value, state.signal);
        } else if (key == "operator") {
            state.operatorName = sanitiseAscii(value);
        } else if (key == "sim") {
            state.sim = sanitiseAscii(value);
        } else if (key == "sms_unread") {
            state.smsUnread = parseInt(value, state.smsUnread);
        } else if (key == "missed_calls") {
            state.missedCalls = parseInt(value, state.missedCalls);
        } else if (key == "call_active") {
            state.callActive = parseBool(value, state.callActive);
        } else if (key == "wifi_mode") {
            state.wifiMode = sanitiseAscii(value);
        } else if (key == "clients") {
            state.clients = parseInt(value, state.clients);
        } else if (key == "ssid") {
            state.ssid = sanitiseAscii(value);
        } else if (key == "key") {
            state.key = sanitiseAscii(value);
        } else if (key == "ip") {
            state.ip = sanitiseAscii(value);
        } else if (key == "battery") {
            state.battery = parseInt(value, state.battery);
        } else if (key == "charging") {
            state.charging = parseBool(value, state.charging);
        } else if (key == "rx_active") {
            state.rxActive = parseBool(value, state.rxActive);
        } else if (key == "tx_active") {
            state.txActive = parseBool(value, state.txActive);
        } else if (key == "rx") {
            state.rx = parseU64(value, state.rx);
        } else if (key == "tx") {
            state.tx = parseU64(value, state.tx);
        } else if (key == "custom1") {
            state.custom1 = sanitiseAscii(value);
        } else if (key == "custom2") {
            state.custom2 = sanitiseAscii(value);
        }
    });
}

bool loadLcdView(const std::string& path, LcdView& view) {
    const std::string text = readTextFile(path);
    if (text.empty()) {
        return false;
    }
    applyLcdViewText(text, view);
    return true;
}

bool loadLcdState(const std::string& path, LcdState& state) {
    const std::string text = readTextFile(path);
    if (text.empty()) {
        return false;
    }
    applyLcdStateText(text, state);
    return true;
}

bool loadLcdNotification(const std::string& path, long now, LcdNotification& notification) {
    const std::string text = readTextFile(path);
    notification = LcdNotification{};
    if (text.empty()) {
        return false;
    }

    const std::size_t tab = text.find('\t');
    if (tab == std::string::npos) {
        return false;
    }

    const std::string expiryText = text.substr(0U, tab);
    char* end = nullptr;
    errno = 0;
    const long expiry = std::strtol(expiryText.c_str(), &end, 10);
    if (errno != 0 || end == expiryText.c_str() || *end != '\0') {
        return false;
    }
    if (expiry <= now) {
        return false;
    }

    notification.text = sanitiseAscii(trim(std::string_view(text).substr(tab + 1U)));
    if (notification.text.empty()) {
        return false;
    }
    notification.active = true;
    notification.secondsLeft = expiry - now;
    return true;
}

}  // namespace panel
