# msm8916 OpenWrt LCD Dashboard

[English](README.md) | [日本語](README_ja.md)

A dashboard implementation for the 128x128 LCD (`/dev/fb0`, 32bpp,
ST7735R) used on msm8916-generation mobile routers and car routers.

It keeps the same file interface and framebuffer interface as the stock
OpenWrt `lcd-dashboard`, but replaces the display with an
information-first layout. It uses only the C++20 standard library and can
be built as a static aarch64/musl binary to replace
`/usr/sbin/lcd-dashboard`.

## UI samples

![scenario comparison](docs/lcd-dashboard_comparison.png)

4x nearest-neighbour preview of the actual 128x128 output:

![actual-size preview](docs/lcd-dashboard_128_4x.png)

From top to bottom, the screen shows:

```text
┌──────────────────────────────────────┐
│ Router                    ▂▄▆█     │  hostname + signal bars
│                                      │
│ NTT docomo                           │  operator (red when no SIM / no service)
│ ● SIM READY                    3/4   │  SIM/service state + signal level
│ ───────────────────────────────────  │
│ (WiFi) WiFi AP          2 clients    │  WiFi mode + client count
│ ↓ DL 1.2G              ↑ UL 346M    │  RX/TX totals + activity indicators
│ ───────────────────────────────────  │
│ [====] 78%              SMS 2        │  battery + notification badge
│ ───────────────────────────────────  │
│ SSID  Router-Home                    │  footer line 1
│ IP    192.168.8.1                    │  footer line 2
└──────────────────────────────────────┘
```

- **Hostname**: `gethostname()` on the device. In previews, use
  `hostname=` in the `state` file or `--hostname`. Long names are scaled
  down automatically and truncated with `..` if they still do not fit.
- **Operator**: `operator` from `state`. Shown in red when there is no SIM
  or no service.
- **State line**: `SIM READY` / `NO SIM` / `NO SERVICE` /
  `INCOMING CALL`. The right side shows the signal level as `0..4 / 4`.
- **WiFi**: `wifi_mode` shown as `AP` / `STA`, together with the number of
  connected clients.
- **Traffic**: `rx` / `tx` totals rounded to `B/K/M/G`. The arrows turn
  blue while `rx_active` / `tx_active` is set.
- **Battery**: `battery` and `charging`. 20% or lower is red; charging is
  blue with a lightning bolt.
- **Notification badge**: priority order is
  `call_active` > `sms_unread` > `missed_calls`.
- **Footer**: reuses the existing UCI `bottom1` / `bottom2` values.
  Defaults are `ssid` and `ip`.
- **Notification popup**: parses `expiry<TAB>text` from `notify` and draws
  a card with `AUTO-HIDE Ns`.

### Color palette

The stock OpenWrt `color_top_bg` / `color_bottom_bg` values are not used.
The screen uses a dark navy background with green, blue, amber, and red
accents.

| Purpose | Color |
| --- | --- |
| Background gradient | `#152832` → `#0B141B` |
| Primary text | `#F3F4F6` |
| Secondary text | `#DAE8ED` |
| Muted text | `#8CA0AA` |
| Separator / inactive | `#52626C` |
| Green accent | `#78D8A2` |
| Blue accent | `#78CAFF` |
| Charging bolt (amber) | `#F3C677` |
| Warning (low battery / no service / incoming call) | `#F08B84` |

### Small text (bitmap font)

On a 128x128 panel, vector strokes at cap heights of 7px or less collapse
into 1px lines, join neighbouring glyphs, or fill in counters. The default
`text_mode=auto` switches text at or below that size to a 4x7 / 1-bit
bitmap font.

![vector vs bitmap font](docs/lcd-dashboard_font.png)

- Applies to the state line, WiFi, traffic, battery, badges, footer, and
  the notification title and countdown.
- The hostname and operator name in the header stay vector.
- Bitmap text is always drawn with hard 1px edges, regardless of the AA
  setting.
- `text_mode` can be `auto` / `vector` / `bitmap`. `bitmap` forces every
  string to the bitmap font for comparison.

### Rotation

Supports the same `rotation=0/90/180/270` as the stock `lcd-dashboard`.
90 degrees is clockwise and 270 degrees is counter-clockwise. The logical
frame is rotated when it is written to `/dev/fb0`.

On some firmware versions, `lcd-dashboard-collect` does not copy the UCI
`rotation` value into `view`. The replacement binary therefore reads
`main.rotation` directly from `/etc/config/lcd-dashboard`. Precedence is
**command line `--rotation` > UCI `main.rotation` > `rotation` in the
`view` file**.

![panel rotation](docs/lcd-dashboard_rotation.png)

### Anti-aliasing

AA ON/OFF, edge width, and minimum stroke width are configurable. The
defaults are `AA on / softness 0.55px / min-stroke 0.8px`.

![AA comparison](docs/lcd-dashboard_aa.png)

## Building

Requirements:

- A C++20-capable `g++` or `clang++`
- `make` (optional; without it, `build.sh` calls `g++` directly)
- Python 3 (only for regenerating sample images; standard library only)

No external libraries need to be installed.

### x64 preview

```sh
git clone https://github.com/tkztkztkz/openwrt-lcd-dashboard.git
cd openwrt-lcd-dashboard

./build.sh
./build/lcd-dashboard-preview --help
```

`./build.sh` creates `build/lcd-dashboard-preview`. To use the Makefile
directly:

```sh
make
make test
```

To compile without `make`:

```sh
g++ -std=c++20 -O2 -Isrc \
    src/canvas.cpp src/renderer.cpp src/font.cpp src/lcd_state.cpp \
    src/lcd_config.cpp src/lcd_dashboard.cpp src/bmp.cpp src/lcd_main.cpp \
    -o build/lcd-dashboard-preview
```

### Device binary (aarch64 / musl / static)

The msm8916 firmware target is aarch64 (musl). `lcd-dashboard` is a
short-lived process started periodically by `lcd-dashboardd`, so it is
built **fully static** to avoid installing libstdc++ on the device.

```sh
# The first run downloads the musl.cc aarch64 toolchain into .toolchain/
./tools/build_device.sh

file build-aarch64/lcd-dashboard
# ELF 64-bit LSB executable, ARM aarch64, ... statically linked, stripped
```

If the toolchain is already available:

```sh
TOOLCHAIN_DIR=/path/to/aarch64-linux-musl-cross ./tools/build_device.sh
```

To build directly through the Makefile:

```sh
PATH=/path/to/aarch64-linux-musl-cross/bin:$PATH make device
```

You can also specify an arbitrary cross compiler with `CROSS_CXX`:

```sh
CROSS_CXX=/path/to/aarch64-linux-musl-g++ ./build.sh device
```

### Tests

```sh
./build.sh test
```

The tests cover:

- `view` / `state` / UCI parsing
- Rotation mapping (0 / 90 / 180 / 270)
- 128x128 render size and presence of accent colors and text
- Display changes for hostname, no SIM, low battery, and charging
- Notification overlay
- BMP header, 24-bit output, and size
- Rendering at alternate resolutions such as 512x512

## Using the preview

Adding `--preview` writes a 24-bit BMP instead of touching `/dev/fb0`.
I/O is simulated with files under `preview/`.

The examples below write to `out/`. Create the directory first.

```sh
mkdir -p out

./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --output out/lcd-dashboard_4g-lte.bmp
```

To convert a BMP to PNG:

```sh
python3 tools/bmp_to_png.py out/lcd-dashboard_4g-lte.bmp /tmp/lcd.png --scale 4
```

Edit `rotation` and `bottom1` / `bottom2` in `preview/view`, or the keys
in `preview/*/state`, to change the preview. To test rotation and AA
through UCI, pass a UCI file with `--config`.

### Scenarios

`preview/` contains the following scenarios.

| Directory | Contents |
| --- | --- |
| `4g-lte` | Basic connected state (NTT docomo / signal 3/4 / 2 clients / 78%) |
| `4g-lte-busy` | High-load variation of `4g-lte` (KDDI au / signal 4/4 / 4 clients / 64% / high traffic) |
| `no-service` | No SIM / out of service |
| `no-signal` | No signal |
| `weak-signal` | Weak signal (red) |
| `battery-charging` | Charging (blue + bolt) |
| `battery-low` | Low battery (red) |
| `custom-long` | Long hostname / SSID / IP |
| `notification` | SMS notification popup |
| `incoming-call` | Incoming call popup |

The modem does not support 5G NSA, so there is no 5G-only scenario.

Both `4g-lte` and `4g-lte-busy` represent a connected 4G LTE state with a
SIM present. `4g-lte` is the basic example, while `4g-lte-busy` is a
high-load variation with a different operator, signal level, client
count, and traffic volume.

```sh
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte-busy/state \
    --output out/lcd-dashboard_4g-lte-busy.bmp

./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/battery-low/state --output out/lcd-dashboard_battery-low.bmp
```

Notifications can be reproduced with `--notify` and `--now`. Fixing
`--now` makes the countdown deterministic.

```sh
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/notification/state --notify preview/notification/notify \
    --now 1700000000 --output out/lcd-dashboard_notification.bmp

./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/incoming-call/state --notify preview/incoming-call/notify \
    --now 1700000000 --output out/lcd-dashboard_incoming-call.bmp
```

### Rotation preview

`--panel-preview` rotates the BMP in the same orientation that would be
written to `/dev/fb0`. Without it, the BMP is the upright design frame.

```sh
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --rotation 90 --panel-preview \
    --output out/lcd-dashboard_rotate90.bmp
```

The direct UCI `main.rotation` path can be checked with the same command.

```sh
{
    echo "config dashboard 'main'"
    echo "    option rotation '90'"
} > /tmp/lcd-rotation.uci

./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --config /tmp/lcd-rotation.uci \
    --panel-preview --output out/lcd-dashboard_uci-rotate90.bmp
```

### AA and fonts

```sh
# AA OFF (1-bit + 1px stroke snapping)
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --aa off --output out/lcd-dashboard_aa-off.bmp

# Sharper / softer edges
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --aa-softness 0.35 --output out/aa-035.bmp
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --aa-softness 1.0 --output out/aa-10.bmp

# Minimum stroke width
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --min-stroke 1.0 --output out/min1.bmp

# Font selection
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --text-mode vector \
    --output out/lcd-dashboard_font-vector.bmp
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --text-mode auto \
    --output out/lcd-dashboard_font-auto.bmp

# Read a UCI file for the preview (CLI options take precedence)
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --config preview/render.uci \
    --output out/uci-aa.bmp
```

### Regenerating all samples

```sh
./build.sh samples
# or
make samples
```

The following files are regenerated:

```text
out/lcd-dashboard_*.bmp
out/lcd-dashboard_rotate{0,90,180,270}.bmp
out/lcd-dashboard_aa-*.bmp
out/lcd-dashboard_font-*.bmp
docs/lcd-dashboard_comparison.png
docs/lcd-dashboard_rotation.png
docs/lcd-dashboard_aa.png
docs/lcd-dashboard_font.png
docs/lcd-dashboard_128_4x.png
```

`out/` is ignored by `.gitignore`. Only the comparison sheet PNGs are
committed to the repository.

## Replacing files on the device

The existing `lcd-dashboardd`, `lcd-dashboard-collect`, and init scripts
do not need to be changed. Only the `/usr/sbin/lcd-dashboard` binary is
replaced.

### 1. Back up the original binary

Run this on the device.

```sh
cp /usr/sbin/lcd-dashboard /usr/sbin/lcd-dashboard.stock
```

### 2. Transfer the built binary

Run this on the host.

```sh
scp build-aarch64/lcd-dashboard root@192.168.8.1:/tmp/lcd-dashboard
```

### 3. Replace the binary

Run this on the device.

```sh
chmod 755 /tmp/lcd-dashboard
mv /tmp/lcd-dashboard /usr/sbin/lcd-dashboard
```

### 4. Render once manually to check

```sh
/usr/sbin/lcd-dashboard
```

`lcd-dashboardd` calls the new binary on the next refresh (5 seconds by
default). To redraw immediately:

```sh
/usr/sbin/lcd-dashboard-collect
/usr/sbin/lcd-dashboard
```

### Rollback

```sh
cp /usr/sbin/lcd-dashboard.stock /usr/sbin/lcd-dashboard
```

## OpenWrt configuration

### Compatibility with the existing interface

| Item | Behavior |
| --- | --- |
| `/etc/config/lcd-dashboard` | Reads `main.rotation` / `aa` / `aa_softness` / `min_stroke` / `text_mode` directly |
| `/var/run/lcd-dashboard/view` | Reads `rotation`, `bottom1/2` (`color_*` is accepted but unused) |
| `/var/run/lcd-dashboard/state` | Reads every key from `lcd-dashboard-collect`; `hostname=` takes precedence |
| `/var/run/lcd-dashboard/notify` | Reads `expiry<TAB>text` |
| `/dev/fb0` | `mmap`s a 128x128 / 32bpp framebuffer and draws into it |
| Rotation | Applies `0/90/180/270` with the same mapping as the stock implementation; precedence is CLI > UCI > view |
| Color | Swaps R/B for the ST7735R BGR layout |
| Backlight | Never touched (still owned by `lcd-control`) |
| Daemon model | Draws once and exits; still called by `lcd-dashboardd` as before |

The fixed layout does not use `top_left`, `top_right`, or `tile1..4`.
LuCI rotation and footer settings are honored, but colors stay on the
fixed palette and `color_*` is ignored.

### Hostname

The OpenWrt hostname is configured in `/etc/config/system`.

```sh
config system 'system'
    option hostname 'Router'
```

To change it through UCI:

```sh
uci set system.@system[0].hostname='Router'
uci commit system
# Also update the running kernel hostname (or reboot)
hostname Router
```

`lcd-dashboard-collect` does not write `hostname` into `state`, so the
device uses `gethostname()`. If the collector should provide a different
name, adding `hostname=$(cat /proc/sys/kernel/hostname)` to `state` also
works.

### Rotation

```sh
# /etc/config/lcd-dashboard
config dashboard 'main'
    option rotation '90'
```

To change it through UCI:

```sh
uci set lcd-dashboard.main.rotation='90'
uci commit lcd-dashboard
# Applied on the next render; render manually for an immediate update
/usr/sbin/lcd-dashboard
```

- Valid values are `0`, `90`, `180`, and `270`.
- Invalid values are ignored; the `view` value (or `0` if absent) is used.
- The replacement binary reads `/etc/config/lcd-dashboard` directly, so
  rotation works even if `lcd-dashboard-collect` does not copy it into
  `view`.
- How `lcd-dashboard-ctl --set rotation=...` updates `view` or UCI depends
  on the firmware. Use `uci set` when you need to be sure.

### AA and fonts

Add these to the `main` section of `/etc/config/lcd-dashboard`.

```sh
uci set lcd-dashboard.main.aa='on'
uci set lcd-dashboard.main.aa_softness='0.55'
uci set lcd-dashboard.main.min_stroke='0.8'
uci set lcd-dashboard.main.text_mode='auto'
uci commit lcd-dashboard
```

- `aa`: `on` / `off` (`1` / `0` also accepted)
- `aa_softness`: `0.1` to `4.0` (smaller is sharper)
- `min_stroke`: `0.0` to `4.0`
- `text_mode`: `auto` / `vector` / `bitmap` (default `auto`; text at 7px
  or less uses the bitmap font)
- The replacement binary reads `rotation` and the AA settings directly
  from `/etc/config/lcd-dashboard`, so `lcd-dashboard-collect` does not
  need to be changed.
- `lcd-dashboard-ctl --set` only validates existing keys, so change AA
  settings directly with `uci set`.
- Changes apply on the next render (5 seconds by default). Run
  `/usr/sbin/lcd-dashboard` for an immediate update.

### Footer

The existing UCI `bottom1` / `bottom2` values are reused as the two footer
lines.

```sh
uci set lcd-dashboard.main.bottom1='ssid'
uci set lcd-dashboard.main.bottom2='ip'
uci commit lcd-dashboard
```

You can select values such as `ssid`, `key`, `ip`, `operator`, `custom1`,
and `custom2`. Defaults are `ssid` and `ip`. If an existing configuration
has `bottom2=key`, the WiFi key is shown.

### rc.local tips

If the framebuffer console cursor remains after boot, or kernel messages
scroll over the LCD and disturb the dashboard, `/etc/rc.local` can
suppress them. On OpenWrt, add the lines before the final `exit 0`.

To try the settings manually over SSH first:

```sh
# Stop the cursor from blinking
echo 0 > /sys/class/graphics/fbcon/cursor_blink

# Hide the VT cursor itself (use the active VT)
printf '\033[?25l' > /dev/tty1

# Only high-severity kernel messages on the console
dmesg -n 3
```

Example addition to `/etc/rc.local`:

```sh
#!/bin/sh
# ... existing configuration ...

# Hide the framebuffer console cursor
[ -w /sys/class/graphics/fbcon/cursor_blink ] && \
    echo 0 > /sys/class/graphics/fbcon/cursor_blink
[ -w /dev/tty1 ] && printf '\033[?25l' > /dev/tty1

# Limit console kernel messages to err and above
dmesg -n 3

exit 0
```

- Smaller log-level numbers are more severe (`0=emerg`, `3=err`,
  `7=debug`). `dmesg -n 3` prints only `err` and above to the console.
  Use `dmesg -n 1` for `emerg` only, or `dmesg -n 7` for everything.
- This only suppresses console output. Kernel logs are not deleted and
  remain available through `dmesg` or `logread`.
- On kernels without `cursor_blink`, that line does nothing.
- If `/dev/tty1` is not the active VT, the `printf` cursor-hide sequence
  may not take effect. In that case, consider detaching fbcon below.

If the cursor still remains, you can detach fbcon from the LCD entirely.
This removes console text as well as the cursor, so prepare SSH or a
serial console for recovery before trying it.

```sh
# Detach fbcon from /dev/fb0 (the LCD becomes dashboard-only)
for vtcon in /sys/class/vtconsole/vtcon*; do
    if grep -qiE 'frame buffer|fbcon' "$vtcon/name" 2>/dev/null; then
        echo 0 > "$vtcon/bind"
    fi
done
```

`lcd-dashboard` still uses `/dev/fb0` directly, so the dashboard keeps
rendering. This is the last resort when you want to remove the cursor and
console output completely.

## Repository layout

```text
src/
  geometry.hpp      colors, points, rectangles
  canvas.*          RGB888 framebuffer and compositing
  renderer.*        vector drawing (SDF anti-aliasing)
  font.*            custom vector stroke font + 4x7 bitmap font
  lcd_state.*       parser for the on-device view/state/notify files
  lcd_config.*      UCI render-setting parser
  lcd_dashboard.*   on-device replacement 128x128 layout
  lcd_main.cpp      CLI for device fb0 / preview BMP
  bmp.*             24-bit BMP writer
preview/
  view              simulated view (rotation, footer)
  render.uci        simulated UCI settings (AA, rotation)
  */state           per-scenario state
  */notify          notification scenarios
tests/
  test_lcd.cpp      parsing, rendering, rotation, and BMP tests
tools/
  bmp_to_png.py               BMP to PNG preview helper
  make_aa_comparison.py       shared comparison-sheet helpers
  make_lcd_comparison.py      scenario comparison sheet
  make_lcd_rotation.py        rotation comparison sheet
  make_lcd_aa.py              AA comparison sheet
  make_lcd_font.py            vector/bitmap font comparison sheet
  generate_lcd_samples.sh     generate all samples
  build_device.sh             cross-build the static aarch64/musl binary
```

## Rendering pipeline

1. `lcd-dashboard-collect` updates `view` / `state` / `notify`.
2. `lcd_main.cpp` reads them and builds `LcdState` / `LcdView`.
3. `renderLcdDashboard()` draws the UI in a 128x128 design coordinate
   system.
4. `Renderer` draws rounded rectangles, lines, circles, polylines, and
   radial glows with SDFs (signed distance fields), computing per-pixel
   coverage according to the AA settings. With AA OFF it produces 1-bit
   output and snaps strokes at or below `min_stroke` to 1px Bresenham
   lines.
5. Text automatically switches between the vector stroke font and the
   4x7 bitmap font based on size.
6. On the device, `writeFramebuffer()` applies `rotation` and writes BGR
   32bpp words to `/dev/fb0`. In previews, `writeBmp()` saves a 24-bit
   BMP.

Using vector drawing avoids scattering 128x128 pixel values throughout
the code and keeps the layout in one design coordinate system. The same
drawing code can also render at other resolutions.

## Limitations and future ideas

- The font is ASCII only. Non-ASCII characters in an SSID become `?`.
- Colors are a fixed palette. UCI `color_*` is currently ignored.
- Traffic is shown as cumulative bytes, not a rate (the collector does
  not provide a rate).
- The whole 128x128 frame is redrawn every time; there is no partial
  redraw (same as the stock implementation).
- `top_left` / `tile*` are unused. If needed, replace the layout in
  `renderLcdDashboard()`; the drawing primitives can be reused as-is.
- For panels with very different aspect ratios, such as wide panels,
  replace the layout in `lcd_dashboard.cpp`.

## Verified

- The x64 preview and the aarch64 binary (run with qemu-aarch64) produce
  nearly identical BMPs (at most a 1-level difference from floating-point
  rounding).
- `./build.sh test` passes the parsing, rendering, rotation, and BMP
  tests.
- Scenarios for 4G connected (basic and high load), no SIM, no service,
  weak signal, charging, low battery, notification, and incoming call.
- Panel rotation previews at 0 / 90 / 180 / 270 degrees.

## License

This project is released under the [MIT License](LICENSE).

Copyright (c) 2026 __tkz__

