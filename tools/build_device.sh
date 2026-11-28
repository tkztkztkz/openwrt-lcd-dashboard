#!/bin/sh
# Cross-build the drop-in lcd-dashboard binary for the msm8916 firmware.
#
# The firmware target is aarch64/musl, so a fully static musl binary can replace
# /usr/sbin/lcd-dashboard without installing libstdc++ or an extra runtime.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
TOOLCHAIN_DIR=${TOOLCHAIN_DIR:-"$ROOT/.toolchain/aarch64-linux-musl-cross"}
CXX="$TOOLCHAIN_DIR/bin/aarch64-linux-musl-g++"

if [ ! -x "$CXX" ]; then
    echo "Downloading the aarch64 musl toolchain to $TOOLCHAIN_DIR ..." >&2
    mkdir -p "$(dirname -- "$TOOLCHAIN_DIR")"
    ARCHIVE="$TOOLCHAIN_DIR.tgz"
    # musl.cc currently serves an expired certificate; -k keeps the download
    # reproducible on a minimal host.  Set CURL_INSECURE=0 to require TLS.
    if [ "${CURL_INSECURE:-1}" = 0 ]; then
        curl -L --fail --retry 3 -o "$ARCHIVE" \
            https://musl.cc/aarch64-linux-musl-cross.tgz
    else
        curl -k -L --fail --retry 3 -o "$ARCHIVE" \
            https://musl.cc/aarch64-linux-musl-cross.tgz
    fi
    tar xzf "$ARCHIVE" -C "$(dirname -- "$TOOLCHAIN_DIR")"
    rm -f "$ARCHIVE"
fi

cd "$ROOT"
CROSS_CXX="$CXX" ./build.sh device
