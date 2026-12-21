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

# ---- Check aboot integration sources ----
ABOOT_DIR="${SCRIPT_DIR}/../aboot"
if [ ! -f "${ABOOT_DIR}/core/boot_manager.c" ]; then
    echo "ERROR: aboot sources not found at ${ABOOT_DIR}"
    echo "Keep app/ and aboot/ as sibling directories."
    exit 1
fi
echo "  aboot:      ${ABOOT_DIR}"
echo ""

# ---- Clean + Configure ----
rm -rf "${BUILD_DIR}"
mkdir -p "${BUILD_DIR}"

cmake \
    -DCMAKE_TOOLCHAIN_FILE="${SCRIPT_DIR}/cmake/arm-none-eabi-s32k144.cmake" \
    -S "${SCRIPT_DIR}" \
    -B "${BUILD_DIR}"

# ---- Build ----
cmake --build "${BUILD_DIR}" -- -j"$(nproc)"

echo ""
echo "============================================"
echo "  Build complete"
echo "============================================"
echo ""
echo "  Output files (standalone APP0 image for aboot SBL):"
ls -lh "${BUILD_DIR}/output."* 2>/dev/null || true
echo ""

# ---- Size report ----
if command -v arm-none-eabi-size &>/dev/null; then
    echo "  Memory usage:"
    arm-none-eabi-size "${BUILD_DIR}/output.elf"
fi
