#!/bin/sh
set -eu

# Zero-dependency build entry point.  "make" is used when available, so the
# Makefile remains the single source of truth for normal development.
if command -v make >/dev/null 2>&1; then
    exec make "$@"
fi

CXX=${CXX:-g++}
CXXFLAGS=${CXXFLAGS:--std=c++20 -O2 -g -Wall -Wextra -Wpedantic -Wshadow}
CPPFLAGS=${CPPFLAGS:--Isrc}
SOURCES="src/canvas.cpp src/renderer.cpp src/font.cpp src/lcd_state.cpp \
    src/lcd_config.cpp src/lcd_dashboard.cpp src/bmp.cpp src/lcd_main.cpp"
CROSS_CXX=${CROSS_CXX:-aarch64-linux-musl-g++}
CROSS_CXXFLAGS=${CROSS_CXXFLAGS:--std=c++20 -Os -ffunction-sections -fdata-sections \
    -Wall -Wextra -Wpedantic -Wshadow -static -no-pie -Wl,--gc-sections -s}

mkdir -p build

build_lcd() {
    # shellcheck disable=SC2086
    "$CXX" $CPPFLAGS $CXXFLAGS $SOURCES -o build/lcd-dashboard-preview
}

run_tests() {
    # shellcheck disable=SC2086
    "$CXX" $CPPFLAGS $CXXFLAGS src/canvas.cpp src/renderer.cpp src/font.cpp \
        src/lcd_state.cpp src/lcd_config.cpp src/lcd_dashboard.cpp src/bmp.cpp \
        tests/test_lcd.cpp -o build/lcd_tests
    ./build/lcd_tests
}

case "${1:-}" in
    test)
        run_tests
        ;;
    lcd)
        build_lcd
        echo "built build/lcd-dashboard-preview"
        ;;
    samples|lcd-samples)
        build_lcd
        exec tools/generate_lcd_samples.sh
        ;;
    device)
        mkdir -p build-aarch64
        # shellcheck disable=SC2086
        "$CROSS_CXX" $CROSS_CXXFLAGS $CPPFLAGS $SOURCES \
            -o build-aarch64/lcd-dashboard
        file build-aarch64/lcd-dashboard
        ;;
    clean)
        rm -rf build build-aarch64
        ;;
    *)
        build_lcd
        echo "built build/lcd-dashboard-preview"
        ;;
esac
