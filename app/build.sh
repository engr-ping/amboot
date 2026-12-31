#!/usr/bin/env bash
#---------------------------------------------------------------
#  build.sh — Build CanUdsPlatform for FRDM-S32K144
#
#  Usage:
#    ./build.sh
#
#  ARM_GCC_DIR and NINJA may be set to override the Windows/Git Bash defaults.
#  BUILD_DIR may be set to use a separate CMake build directory.
#---------------------------------------------------------------
set -euo pipefail

# ---- Configuration ----
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${BUILD_DIR:-${SCRIPT_DIR}/build}"
ARM_GCC_DIR="${ARM_GCC_DIR:-C:/Applications/App111-NXP/S32DS.3.6.6/S32DS/build_tools/gcc_v10.2/gcc-10.2-arm32-eabi/bin}"
NINJA="${NINJA:-C:/Applications/App107-mingw64/mingw64/bin/ninja.exe}"
NINJA_BIN_DIR="$(dirname "$NINJA")"
CMAKE_SCRIPT_DIR="${SCRIPT_DIR}"
CMAKE_BUILD_DIR="${BUILD_DIR}"
CMAKE_NINJA="${NINJA}"
if command -v cygpath &>/dev/null; then
    ARM_GCC_DIR="$(cygpath -u "$ARM_GCC_DIR")"
    NINJA_BIN_DIR="$(cygpath -u "$NINJA_BIN_DIR")"
    BUILD_DIR="$(cygpath -u "$BUILD_DIR")"
    CMAKE_SCRIPT_DIR="$(cygpath -m "$SCRIPT_DIR")"
    CMAKE_BUILD_DIR="$(cygpath -m "$BUILD_DIR")"
    CMAKE_NINJA="$(cygpath -m "$NINJA")"
fi
export PATH="${NINJA_BIN_DIR}:${ARM_GCC_DIR}:${PATH}"

echo "============================================"
echo "  CanUdsPlatform — S32K144 Build"
echo "============================================"
echo "  Build dir: ${BUILD_DIR}"
echo ""

# ---- Validate toolchain ----
if ! command -v arm-none-eabi-gcc &>/dev/null; then
    echo "ERROR: arm-none-eabi-gcc not found."
    echo "Set ARM_GCC_DIR to the directory containing the ARM GCC toolchain."
    exit 1
fi
echo "  Toolchain: $(arm-none-eabi-gcc --version | head -1)"
echo ""

# ---- Check amboot (auto mcu bootloader) sources ----
AMBOOT_DIR="${SCRIPT_DIR}/../boot"
if [ ! -f "${SCRIPT_DIR}/src/svc/amboot/boot_manager.c" ] || [ ! -f "${AMBOOT_DIR}/CMakeLists.txt" ]; then
    echo "ERROR: amboot sources not found under ${SCRIPT_DIR} or ${AMBOOT_DIR}"
    echo "Keep app/ and boot/ as sibling directories."
    exit 1
fi
echo "  amboot boot: ${AMBOOT_DIR}"
echo "  app amboot:  ${SCRIPT_DIR}/src/svc/amboot"
echo ""

# ---- Clean + Configure ----
rm -rf "${BUILD_DIR}"
mkdir -p "${BUILD_DIR}"

cmake -G Ninja \
    -DCMAKE_MAKE_PROGRAM="${CMAKE_NINJA}" \
    -DCMAKE_TOOLCHAIN_FILE="${CMAKE_SCRIPT_DIR}/tools/arm-none-eabi-s32k144.cmake" \
    -S "${CMAKE_SCRIPT_DIR}" \
    -B "${CMAKE_BUILD_DIR}"

# ---- Build ----
cmake --build "${CMAKE_BUILD_DIR}" --parallel

echo ""
echo "============================================"
echo "  Build complete"
echo "============================================"
echo ""
echo "  JTAG (PBL + APP0 + validity phrase):"
ls -lh "${BUILD_DIR}/JTAG/"
echo "  PBL download (APP0 only):"
ls -lh "${BUILD_DIR}/PBL/"
echo ""

# ---- Size report ----
if command -v arm-none-eabi-size &>/dev/null; then
    echo "  Memory usage:"
    arm-none-eabi-size "${CMAKE_BUILD_DIR}/output.elf"
fi
