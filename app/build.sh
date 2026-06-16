#!/usr/bin/env bash
#---------------------------------------------------------------
#  build.sh — Build CanUdsPlatform for FRDM-S32K144
#
#  Usage:
#    ./build.sh
#
#  Prerequisites:
#    1. ARM GCC toolchain:  sudo apt install gcc-arm-none-eabi
#    2. CMake >= 3.28
#    FreeRTOS source is included in the project under freertos/
#---------------------------------------------------------------
set -euo pipefail

# ---- Configuration ----
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${SCRIPT_DIR}/build"
echo "============================================"
echo "  CanUdsPlatform — S32K144 Build"
echo "============================================"
echo "  Build dir: ${BUILD_DIR}"
echo ""

# ---- Validate toolchain ----
if ! command -v arm-none-eabi-gcc &>/dev/null; then
    echo "ERROR: arm-none-eabi-gcc not found."
    echo "Install with: sudo apt install gcc-arm-none-eabi"
    exit 1
fi
echo "  Toolchain: $(arm-none-eabi-gcc --version | head -1)"
echo ""

# ---- Check bootloader binary ----
BOOTLOADER_BIN="${SCRIPT_DIR}/../carboot/build/bootloader.bin"
if [ ! -f "${BOOTLOADER_BIN}" ]; then
    echo "  WARNING: Bootloader binary not found at:"
    echo "    ${BOOTLOADER_BIN}"
    echo "  Boot image will not be embedded."
    echo "  Build the bootloader first:"
    echo "    cd ../carboot && mkdir -p build && cd build && cmake -DCHIP=S32K144 -DBUS=CANFD .. && make -j\$(nproc)"
    echo ""
    BOOTLOADER_BIN=""
fi
if [ -n "${BOOTLOADER_BIN}" ]; then
    echo "  Bootloader: ${BOOTLOADER_BIN}"
    boot_size=$(wc -c < "${BOOTLOADER_BIN}")
    echo "  Boot size:  ${boot_size} bytes"
    if [ "${boot_size}" -gt 32768 ]; then
        echo "  ERROR: Bootloader exceeds 32 KB limit!"
        exit 1
    fi
fi
echo ""

# ---- Clean + Configure ----
rm -rf "${BUILD_DIR}"
mkdir -p "${BUILD_DIR}"

cmake \
    -DCMAKE_TOOLCHAIN_FILE="${SCRIPT_DIR}/cmake/arm-none-eabi-s32k144.cmake" \
    -DBOOTLOADER_BIN_PATH="${BOOTLOADER_BIN}" \
    -S "${SCRIPT_DIR}" \
    -B "${BUILD_DIR}"

# ---- Build ----
cmake --build "${BUILD_DIR}" -- -j"$(nproc)"

echo ""
echo "============================================"
echo "  Build complete"
echo "============================================"
echo ""
echo "  Output files:"
ls -lh "${BUILD_DIR}/output."* 2>/dev/null || true
echo ""

# ---- Size report ----
if command -v arm-none-eabi-size &>/dev/null; then
    echo "  Memory usage:"
    arm-none-eabi-size "${BUILD_DIR}/output.elf"
    if [ -n "${BOOTLOADER_BIN}" ]; then
        image_size=$(wc -c < "${BUILD_DIR}/output.bin")
        echo "  Combined image: ${image_size} bytes"
    fi
fi
