#!/usr/bin/env bash
# aboot - 编译 PBL（可选 SBL）并启动 TRACE32 刷写/校验/调试
#
# 用法（Git Bash）:
#   boot/tools/build_flash_t32.sh build   # 仅编译
#   boot/tools/build_flash_t32.sh flash   # 编译 + 启动 TRACE32（cmm 负责刷写、校验并停在 Reset_Handler）
#   BUILD_SBL=1 boot/tools/build_flash_t32.sh build   # 额外编译 SBL 镜像
#
# 环境变量（均有默认值，按本机路径修改即可）:
#   ARM_GCC_DIR  S32DS 自带 GCC 10.2 的 bin 目录（与示例 .cproject 一致）
#   HOST_GCC     主机 gcc（用于 CMake 主机目标与 CTest）
#   NINJA        ninja（使用 Ninja 生成器；HighTec make 会把 D:/... 路径切坏）
#   T32_EXE      TRACE32 ARM 可执行文件 t32marm.exe
#   T32_CONFIG   TRACE32 配置文件 config.t32（需含 ID）
#   BUILD_DIR    CMake 构建目录（默认 boot/build；cmm 默认读取 boot/build/arm/aboot-pbl.elf）

set -euo pipefail

MODE="${1:-flash}"
case "$MODE" in
    build|flash) ;;
    *) echo "用法: $0 [build|flash]" >&2; exit 2 ;;
esac

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BOOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$BOOT_DIR/build}"
ARM_GCC_DIR="${ARM_GCC_DIR:-C:/Applications/App111-NXP/S32DS.3.6.6/S32DS/build_tools/gcc_v10.2/gcc-10.2-arm32-eabi/bin}"
HOST_GCC="${HOST_GCC:-C:/Applications/App107-mingw64/mingw64/bin/gcc.exe}"
NINJA="${NINJA:-C:/Applications/App107-mingw64/mingw64/bin/ninja.exe}"
T32_EXE="${T32_EXE:-C:/T32/bin/windows64/t32marm.exe}"
T32_CONFIG="${T32_CONFIG:-C:/T32/config.t32}"
CMM="$SCRIPT_DIR/aboot_s32k144_flash_debug.cmm"
PBL_ELF="$BUILD_DIR/arm/aboot-pbl.elf"

export PATH="$(dirname "$NINJA"):$(dirname "$HOST_GCC"):$ARM_GCC_DIR:$PATH"

# ---------------------------------------------------------------- 编译
echo "[1/2] CMake 配置: $BUILD_DIR"
cmake -S "$BOOT_DIR" -B "$BUILD_DIR" -G Ninja \
    -DCMAKE_MAKE_PROGRAM="$NINJA" \
    -DCMAKE_C_COMPILER="$HOST_GCC" \
    -DABOOT_ARM_GCC="$ARM_GCC_DIR/arm-none-eabi-gcc.exe" \
    -DABOOT_ARM_OBJCOPY="$ARM_GCC_DIR/arm-none-eabi-objcopy.exe"

echo "[1/2] 编译 arm-pbl"
cmake --build "$BUILD_DIR" --target arm-pbl
if [[ "${BUILD_SBL:-0}" == "1" ]]; then
    echo "[1/2] 编译 arm-sbl"
    cmake --build "$BUILD_DIR" --target arm-sbl
fi

if [[ ! -f "$PBL_ELF" ]]; then
    echo "错误: 未生成 $PBL_ELF" >&2
    exit 1
fi
"$ARM_GCC_DIR/arm-none-eabi-size.exe" "$PBL_ELF"

if [[ "$MODE" == "build" ]]; then
    echo "编译完成（仅 build，未启动 TRACE32）。"
    exit 0
fi

# ---------------------------------------------------------------- TRACE32
for f in "$T32_EXE" "$T32_CONFIG" "$CMM"; do
    if [[ ! -f "$f" ]]; then
        echo "错误: 找不到 $f（请用环境变量 T32_EXE / T32_CONFIG 指定）" >&2
        exit 1
    fi
done

echo "[2/2] 启动 TRACE32: 刷写 + 校验 + 停在 Reset_Handler"
# TRACE32 命令行: t32marm.exe -c <config>.t32 -s <startup>.cmm（与官方演示脚本一致）
CFG_WIN="$(cygpath -m "$T32_CONFIG")"
CMM_WIN="$(cygpath -m "$CMM")"
nohup "$T32_EXE" -c "$CFG_WIN" -s "$CMM_WIN" >/dev/null 2>&1 &
echo "TRACE32 已启动（后台）。查看 PowerView 窗口的 PRACTICE 输出确认 [PASS]/[FAIL]。"
