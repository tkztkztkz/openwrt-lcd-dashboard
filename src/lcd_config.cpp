#include "lcd_config.hpp"

#include <cerrno>
#include <cstdlib>
#include <string>
#include <string_view>

#include "lcd_state.hpp"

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

std::string unquote(std::string_view value) {
    value = trim(value);
    if (value.size() >= 2U) {
        const char first = value.front();
        const char last = value.back();
        if ((first == '\'' && last == '\'') || (first == '"' && last == '"')) {
            value.remove_prefix(1U);
            value.remove_suffix(1U);
        }
    }
    return std::string(value);
}

bool parseBool(std::string_view text, bool fallback) {
    const std::string value = unquote(text);
    if (value == "1" || value == "true" || value == "yes" || value == "on") {
        return true;
    }
    if (value == "0" || value == "false" || value == "no" || value == "off") {
        return false;
    }
    return fallback;
}

TextMode parseTextMode(std::string_view text, TextMode fallback) {
    const std::string value = unquote(text);
    if (value == "auto") {
        return TextMode::Auto;
    }
    if (value == "vector") {
        return TextMode::Vector;
    }
    if (value == "bitmap") {
        return TextMode::Bitmap;
    }
    return fallback;
}

bool parseFloat(std::string_view text, float& out) {
    const std::string value = unquote(text);
    char* end = nullptr;
    errno = 0;
    const float parsed = std::strtof(value.c_str(), &end);
    if (errno != 0 || end == value.c_str() || *end != '\0' || parsed != parsed) {
        return false;
    }
    out = parsed;
    return true;
}

bool parseRotation(std::string_view text, int& out) {
    const std::string value = unquote(text);
    char* end = nullptr;
    errno = 0;
    const long parsed = std::strtol(value.c_str(), &end, 10);
    if (errno != 0 || end == value.c_str() || *end != '\0') {
        return false;
    }
    if (parsed != 0 && parsed != 90 && parsed != 180 && parsed != 270) {
        return false;
    }
    out = static_cast<int>(parsed);
    return true;
}

std::string firstToken(std::string_view& rest) {
    rest = trim(rest);
    const std::size_t split = rest.find_first_of(" \t");
    const std::string_view token =
        split == std::string_view::npos ? rest : rest.substr(0U, split);
    rest = split == std::string_view::npos ? std::string_view{} : rest.substr(split);
    return unquote(token);
}

}  // namespace

void applyLcdUciText(std::string_view text, LcdRenderSettings& settings) {
    bool inMain = false;
    std::size_t position = 0;
    while (position < text.size()) {
        const std::size_t end = text.find('\n', position);
        std::string_view line = trim(text.substr(
            position, end == std::string_view::npos ? text.size() - position : end - position));
        if (!line.empty() && line.front() != '#') {
            if (line.substr(0U, 6U) == "config") {
                std::string_view rest = line.substr(6U);
                const std::string type = firstToken(rest);
                const std::string name = firstToken(rest);
                inMain = name == "main" || (type == "main" && name.empty());
            } else if (inMain && line.substr(0U, 6U) == "option") {
                std::string_view rest = line.substr(6U);
                const std::string key = firstToken(rest);
                const std::string value = unquote(trim(rest));
                if (key == "rotation") {
                    int parsed = settings.rotation;
                    if (parseRotation(value, parsed)) {
                        settings.rotation = parsed;
                    }
                } else if (key == "aa") {
                    settings.antiAliasing = parseBool(value, settings.antiAliasing);
                } else if (key == "aa_softness" || key == "aa-softness") {
                    float parsed = settings.aaSoftness;
                    if (parseFloat(value, parsed) && parsed >= 0.1F && parsed <= 4.0F) {
                        settings.aaSoftness = parsed;
                    }
                } else if (key == "min_stroke" || key == "min-stroke") {
                    float parsed = settings.minStrokeWidth;
                    if (parseFloat(value, parsed) && parsed >= 0.0F && parsed <= 4.0F) {
                        settings.minStrokeWidth = parsed;
                    }
                } else if (key == "text_mode" || key == "text-mode" || key == "font") {
                    settings.textMode = parseTextMode(value, settings.textMode);
                }
            }
        }
        if (end == std::string_view::npos) {
            break;
        }
        position = end + 1U;
    }
}

bool loadLcdUciSettings(const std::string& path, LcdRenderSettings& settings) {
    const std::string text = readTextFile(path);
    if (text.empty()) {
        return false;
    }
    applyLcdUciText(text, settings);
    return true;
}

}  // namespace panel
