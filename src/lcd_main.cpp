#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

#include <fcntl.h>
#include <linux/fb.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#include "bmp.hpp"
#include "font.hpp"
#include "lcd_config.hpp"
#include "lcd_dashboard.hpp"
#include "lcd_state.hpp"

namespace {

constexpr const char* kDeviceView = "/var/run/lcd-dashboard/view";
constexpr const char* kDeviceState = "/var/run/lcd-dashboard/state";
constexpr const char* kDeviceNotify = "/var/run/lcd-dashboard/notify";
constexpr const char* kDeviceConfig = "/etc/config/lcd-dashboard";
constexpr const char* kFramebuffer = "/dev/fb0";

struct Options {
    bool preview = false;
    bool panelPreview = false;
    std::string viewPath = kDeviceView;
    std::string statePath = kDeviceState;
    std::string notifyPath = kDeviceNotify;
    std::string output = "out/lcd-dashboard.bmp";
    bool viewSet = false;
    bool stateSet = false;
    bool notifySet = false;
    bool outputSet = false;
    long now = 0;
    int rotationOverride = -1;
    std::string hostname;
    bool hostnameSet = false;

    std::string configPath = kDeviceConfig;
    bool configSet = false;
    bool aaSet = false;
    bool aaValue = true;
    bool aaSoftnessSet = false;
    float aaSoftness = 0.55F;
    bool minStrokeSet = false;
    float minStroke = 0.8F;
    bool textModeSet = false;
    panel::TextMode textMode = panel::TextMode::Auto;
};

void printUsage(std::FILE* out, const char* program) {
    std::fprintf(out,
                 "Usage: %s [options]\n"
                 "\n"
                 "Without options the program paints /dev/fb0 (device mode).\n"
                 "With --preview it reads the simulated view/state files and writes a BMP.\n"
                 "\n"
                 "Options:\n"
                 "  --preview            render to BMP instead of /dev/fb0\n"
                 "  --view <path>        view file (default: %s)\n"
                 "  --state <path>       state file (default: %s)\n"
                 "  --notify <path>      notification file (default: %s)\n"
                 "  --output <path>      BMP path in preview mode (default: out/lcd-dashboard.bmp)\n"
                 "  --now <epoch>        fixed clock for deterministic notification previews\n"
                 "  --rotation <deg>     override panel rotation (0, 90, 180, 270)\n"
                 "  --panel-preview      rotate the preview BMP like the physical panel\n"
                 "  --hostname <name>    override the name in the top-left corner\n"
                 "  --aa <on|off>        anti-aliasing (default: on)\n"
                 "  --aa-softness <px>   AA edge ramp width (default: 0.55, range: 0.1..4.0)\n"
                 "  --min-stroke <px>    minimum stroke width (default: 0.8, range: 0..4.0)\n"
                 "  --text-mode <mode>   auto, vector, or bitmap (default: auto)\n"
                 "                       auto uses bitmap at cap height <= 7 px\n"
                 "  --config <path>      UCI file for render settings (default: %s)\n"
                 "  --help               show this message\n"
                 "\n"
                 "Examples:\n"
                 "  %s --preview --state preview/4g-lte/state --output out/lcd.bmp\n"
                 "  %s --preview --state preview/4g-lte/state --rotation 90 \\\n"
                 "      --panel-preview --output out/lcd-rotate90.bmp\n"
                 "  %s --preview --state preview/notification/state \\\n"
                 "      --notify preview/notification/notify --now 1700000000\n",
                 program, kDeviceView, kDeviceState, kDeviceNotify, kDeviceConfig, program,
                 program, program);
}

bool parseInteger(const char* text, long& value) {
    char* end = nullptr;
    errno = 0;
    const long parsed = std::strtol(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0') {
        return false;
    }
    value = parsed;
    return true;
}

bool parseFloat(const char* text, float& value) {
    char* end = nullptr;
    errno = 0;
    const float parsed = std::strtof(text, &end);
    if (errno != 0 || end == text || *end != '\0' || !std::isfinite(parsed)) {
        return false;
    }
    value = parsed;
    return true;
}

bool parseOptions(int argc, char** argv, Options& options, std::string& error) {
    for (int i = 1; i < argc; ++i) {
        const std::string argument(argv[i]);
        if (argument == "--help") {
            printUsage(stdout, argv[0]);
            std::exit(0);
        }
        if (argument == "--preview") {
            options.preview = true;
            continue;
        }
        if (argument == "--panel-preview") {
            options.panelPreview = true;
            options.preview = true;
            continue;
        }
        if (argument == "--view" || argument == "--state" || argument == "--notify" ||
            argument == "--output" || argument == "--now" || argument == "--rotation" ||
            argument == "--hostname" || argument == "--config" || argument == "--aa" ||
            argument == "--aa-softness" || argument == "--min-stroke" ||
            argument == "--text-mode") {
            if (i + 1 >= argc) {
                error = argument + " requires a value";
                return false;
            }
            const std::string value(argv[++i]);
            if (argument == "--view") {
                options.viewPath = value;
                options.viewSet = true;
            } else if (argument == "--state") {
                options.statePath = value;
                options.stateSet = true;
            } else if (argument == "--notify") {
                options.notifyPath = value;
                options.notifySet = true;
            } else if (argument == "--output") {
                options.output = value;
                options.outputSet = true;
                options.preview = true;
            } else if (argument == "--now") {
                long parsed = 0;
                if (!parseInteger(value.c_str(), parsed) || parsed < 0) {
                    error = "invalid value for --now: " + value;
                    return false;
                }
                options.now = parsed;
            } else if (argument == "--hostname") {
                options.hostname = value;
                options.hostnameSet = true;
            } else if (argument == "--config") {
                options.configPath = value;
                options.configSet = true;
            } else if (argument == "--aa") {
                if (value == "on" || value == "true" || value == "1") {
                    options.aaValue = true;
                } else if (value == "off" || value == "false" || value == "0") {
                    options.aaValue = false;
                } else {
                    error = "invalid value for --aa: " + value + " (expected on or off)";
                    return false;
                }
                options.aaSet = true;
            } else if (argument == "--aa-softness") {
                float parsed = 0.0F;
                if (!parseFloat(value.c_str(), parsed) || parsed < 0.1F || parsed > 4.0F) {
                    error = "aa-softness must be between 0.1 and 4.0";
                    return false;
                }
                options.aaSoftness = parsed;
                options.aaSoftnessSet = true;
            } else if (argument == "--min-stroke") {
                float parsed = 0.0F;
                if (!parseFloat(value.c_str(), parsed) || parsed < 0.0F || parsed > 4.0F) {
                    error = "min-stroke must be between 0.0 and 4.0";
                    return false;
                }
                options.minStroke = parsed;
                options.minStrokeSet = true;
            } else if (argument == "--text-mode") {
                if (value == "auto") {
                    options.textMode = panel::TextMode::Auto;
                } else if (value == "vector") {
                    options.textMode = panel::TextMode::Vector;
                } else if (value == "bitmap") {
                    options.textMode = panel::TextMode::Bitmap;
                } else {
                    error = "invalid value for --text-mode: " + value +
                            " (expected auto, vector or bitmap)";
                    return false;
                }
                options.textModeSet = true;
            } else {
                long parsed = 0;
                if (!parseInteger(value.c_str(), parsed) ||
                    (parsed != 0 && parsed != 90 && parsed != 180 && parsed != 270)) {
                    error = "rotation must be 0, 90, 180 or 270";
                    return false;
                }
                options.rotationOverride = static_cast<int>(parsed);
            }
            continue;
        }
        error = "unknown option: " + argument;
        return false;
    }

    if (options.preview) {
        if (!options.viewSet) {
            options.viewPath = "preview/view";
        }
        if (!options.stateSet) {
            options.statePath = "preview/state";
        }
        if (!options.notifySet) {
            options.notifyPath = "preview/notify";
        }
    }
    if (options.now == 0) {
        options.now = static_cast<long>(std::time(nullptr));
    }
    return true;
}

std::string runningHostname() {
    char buffer[256] = {};
    if (::gethostname(buffer, sizeof(buffer) - 1U) == 0) {
        return std::string(buffer);
    }
    return {};
}

// Maps the logical 128x128 frame onto the panel and writes the same BGR-swapped
// 32bpp words as the stock lcd-dashboard.  Returns false when /dev/fb0 is not a
// usable 128x128 32bpp framebuffer (the daemon treats that as a no-op).
bool writeFramebuffer(const panel::Canvas& canvas, int rotation) {
    const int fd = ::open(kFramebuffer, O_RDWR);
    if (fd < 0) {
        return false;
    }

    fb_var_screeninfo vinfo{};
    fb_fix_screeninfo finfo{};
    if (::ioctl(fd, FBIOGET_VSCREENINFO, &vinfo) < 0 ||
        ::ioctl(fd, FBIOGET_FSCREENINFO, &finfo) < 0) {
        ::close(fd);
        return false;
    }
    if (vinfo.xres < 128 || vinfo.yres < 128 || vinfo.bits_per_pixel != 32) {
        ::close(fd);
        return false;
    }

    const std::size_t mapLength = finfo.smem_len;
    if (mapLength == 0U) {
        ::close(fd);
        return false;
    }
    void* mapping =
        ::mmap(nullptr, mapLength, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (mapping == MAP_FAILED) {
        ::close(fd);
        return false;
    }

    auto* framebuffer = static_cast<std::uint32_t*>(mapping);
    const std::size_t stride =
        (finfo.line_length != 0U ? finfo.line_length : vinfo.xres_virtual * 4U) / 4U;

    const panel::Canvas panelCanvas = panel::rotateForPanel(canvas, rotation);
    const int side = std::min({128, panelCanvas.width(), panelCanvas.height()});
    for (int y = 0; y < side; ++y) {
        for (int x = 0; x < side; ++x) {
            const panel::Color color = panelCanvas.pixel(x, y);
            const std::uint32_t rgb = (static_cast<std::uint32_t>(color.r) << 16U) |
                                      (static_cast<std::uint32_t>(color.g) << 8U) |
                                      static_cast<std::uint32_t>(color.b);
            const std::uint32_t panel = ((rgb & 0x0000FFU) << 16U) | (rgb & 0x00FF00U) |
                                        ((rgb & 0xFF0000U) >> 16U);
            framebuffer[static_cast<std::size_t>(y) * stride + static_cast<std::size_t>(x)] =
                panel;
        }
    }

    ::ioctl(fd, FBIOPAN_DISPLAY, &vinfo);
    ::munmap(mapping, mapLength);
    ::close(fd);
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    Options options;
    std::string error;
    if (!parseOptions(argc, argv, options, error)) {
        std::fprintf(stderr, "error: %s\n\n", error.c_str());
        printUsage(stderr, argv[0]);
        return 1;
    }

    panel::LcdView view;
    panel::LcdState state;
    panel::LcdNotification notification;

    if (options.preview) {
        if (!panel::loadLcdView(options.viewPath, view)) {
            std::fprintf(stderr, "warning: using default view (could not read %s)\n",
                         options.viewPath.c_str());
        }
        if (!panel::loadLcdState(options.statePath, state)) {
            std::fprintf(stderr, "warning: using default state (could not read %s)\n",
                         options.statePath.c_str());
        }
        (void)panel::loadLcdNotification(options.notifyPath, options.now, notification);
    } else {
        (void)panel::loadLcdView(options.viewPath, view);
        (void)panel::loadLcdState(options.statePath, state);
        (void)panel::loadLcdNotification(options.notifyPath, options.now, notification);
    }

    if (options.hostnameSet) {
        state.hostname = options.hostname;
    }
    if (state.hostname.empty()) {
        if (options.preview) {
            state.hostname = "Router";
        } else {
            state.hostname = runningHostname();
            if (state.hostname.empty()) {
                state.hostname = "Router";
            }
        }
    }

    panel::LcdRenderSettings renderSettings;
    if (!options.preview || options.configSet) {
        (void)panel::loadLcdUciSettings(options.configPath, renderSettings);
    }
    if (options.aaSet) {
        renderSettings.antiAliasing = options.aaValue;
    }
    if (options.aaSoftnessSet) {
        renderSettings.aaSoftness = options.aaSoftness;
    }
    if (options.minStrokeSet) {
        renderSettings.minStrokeWidth = options.minStroke;
    }
    if (options.textModeSet) {
        renderSettings.textMode = options.textMode;
    }
    // Precedence: command line > /etc/config/lcd-dashboard > view file.
    // Not all lcd-dashboard-collect versions copy rotation into view, so read
    // the UCI option directly when it is present.
    if (renderSettings.rotation >= 0) {
        view.rotation = renderSettings.rotation;
    }
    if (options.rotationOverride >= 0) {
        view.rotation = options.rotationOverride;
    }
    const panel::RenderOptions renderOptions{
        renderSettings.antiAliasing, renderSettings.aaSoftness,
        renderSettings.minStrokeWidth, renderSettings.textMode};

    panel::Canvas canvas =
        panel::renderLcdDashboard(state, view, 128, 128, renderOptions);
    panel::drawLcdNotification(canvas, view, notification, renderOptions);

    if (!options.preview) {
        writeFramebuffer(canvas, view.rotation);
        return 0;
    }

    if (options.panelPreview) {
        canvas = panel::rotateForPanel(canvas, view.rotation);
    }

    if (!panel::writeBmp(canvas, options.output, error)) {
        std::fprintf(stderr, "error: %s\n", error.c_str());
        return 1;
    }

    std::printf("wrote %s (128x128)\n", options.output.c_str());
    if (options.panelPreview) {
        std::printf("panel preview rotation=%d\n", view.rotation);
    }
    std::printf("AA: %s", renderSettings.antiAliasing ? "on" : "off");
    if (renderSettings.antiAliasing) {
        std::printf(" (softness %.2f)", static_cast<double>(renderSettings.aaSoftness));
    }
    const char* textModeName =
        renderSettings.textMode == panel::TextMode::Vector
            ? "vector"
            : (renderSettings.textMode == panel::TextMode::Bitmap ? "bitmap" : "auto");
    std::printf(", min stroke %.2f, text %s\n",
                static_cast<double>(renderSettings.minStrokeWidth), textModeName);
    std::printf("operator=%s signal=%d sim=%s wifi=%s clients=%d battery=%d%s "
                "rx=%s tx=%s ip=%s\n",
                state.operatorName.c_str(), state.signal, state.sim.c_str(),
                state.wifiMode.c_str(), state.clients, state.battery,
                state.charging ? " charging" : "",
                panel::formatBytesCompact(state.rx).c_str(),
                panel::formatBytesCompact(state.tx).c_str(), state.ip.c_str());
    if (notification.active) {
        std::printf("notification=\"%s\" (%lds left)\n", notification.text.c_str(),
                    notification.secondsLeft);
    }
    return 0;
}
