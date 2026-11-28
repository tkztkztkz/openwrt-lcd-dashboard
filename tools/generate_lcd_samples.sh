#!/bin/sh
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT"

./build.sh lcd
mkdir -p out docs

for scenario in \
    4g-lte \
    4g-lte-busy \
    no-service \
    no-signal \
    weak-signal \
    battery-charging \
    battery-low \
    custom-long
do
    ./build/lcd-dashboard-preview --preview --view preview/view \
        --state "preview/${scenario}/state" \
        --output "out/lcd-dashboard_${scenario}.bmp"
done

# Deterministic clock so the countdown reads "6s" in the checked-in preview.
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/notification/state --notify preview/notification/notify \
    --now 1700000000 --output out/lcd-dashboard_notification.bmp
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/incoming-call/state --notify preview/incoming-call/notify \
    --now 1700000000 --output out/lcd-dashboard_incoming-call.bmp

# Physical-panel rotation samples (the BMP is rotated like /dev/fb0 receives it).
for degrees in 0 90 180 270
do
    ./build/lcd-dashboard-preview --preview --view preview/view \
        --state preview/4g-lte/state --rotation "$degrees" --panel-preview \
        --output "out/lcd-dashboard_rotate${degrees}.bmp"
done

# Anti-aliasing samples.
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --aa off \
    --output out/lcd-dashboard_aa-off.bmp
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --aa-softness 0.35 \
    --output out/lcd-dashboard_aa-035.bmp
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --aa-softness 0.55 \
    --output out/lcd-dashboard_aa-055.bmp
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --aa-softness 1.0 \
    --output out/lcd-dashboard_aa-10.bmp
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --aa-softness 1.5 \
    --output out/lcd-dashboard_aa-15.bmp

# Font comparison: vector everywhere vs. automatic bitmap rows.
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --text-mode vector \
    --output out/lcd-dashboard_font-vector.bmp
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --text-mode auto \
    --output out/lcd-dashboard_font-auto.bmp

python3 tools/make_lcd_comparison.py
python3 tools/make_lcd_rotation.py
python3 tools/make_lcd_aa.py
python3 tools/make_lcd_font.py
python3 tools/bmp_to_png.py out/lcd-dashboard_4g-lte.bmp docs/lcd-dashboard_128_4x.png --scale 4
