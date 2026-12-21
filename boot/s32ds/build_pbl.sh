#!/usr/bin/env bash
# One-click build of the aboot PBL S32DS project (aboot/s32ds/aboot_pbl).
#
# Uses the S32DS 3.6.6 headless builder (same engine as the IDE) and the bundled
# NXP GCC 11.4 toolchain. Result: Debug_FLASH/aboot_pbl.elf and .map.
#
# Usage:
#   aboot/s32ds/build_pbl.sh            clean build (default)
#   aboot/s32ds/build_pbl.sh incr       incremental build (keep existing objects)
#
# Environment:
#   S32DS_HOME   S32DS install root (default: /c/Applications/App111-NXP/S32DS.3.6.6)
#   KEEP_WS=1    keep the temporary S32DS workspace for debugging
#
# Exit codes: 0 = build OK, 1 = build failed, 2 = environment / arguments error.

set -u
set -o pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJ_NAME="aboot_pbl"
PROJ_DIR="$SCRIPT_DIR/$PROJ_NAME"
CONFIG="Debug_FLASH"
ELF="$PROJ_DIR/$CONFIG/$PROJ_NAME.elf"

S32DS_HOME="${S32DS_HOME:-/c/Applications/App111-NXP/S32DS.3.6.6}"
S32DSC="$S32DS_HOME/eclipse/s32dsc.exe"
TC_BIN="$S32DS_HOME/S32DS/build_tools/gcc_v11.4/gcc-11.4-arm32-eabi/bin"
SIZE_TOOL="$TC_BIN/arm-none-eabi-size.exe"
OBJDUMP_TOOL="$TC_BIN/arm-none-eabi-objdump.exe"

MODE="clean"
case "${1:-clean}" in
    clean) MODE="clean" ;;
    incr|incremental) MODE="incr" ;;
    -h|--help)
        sed -n '2,15p' "${BASH_SOURCE[0]}"
        exit 0
        ;;
    *)
        echo "error: unknown argument '$1' (use: clean | incr)" >&2
        exit 2
        ;;
esac

log()  { printf '[build_pbl] %s\n' "$*"; }
fail() { printf '[build_pbl] ERROR: %s\n' "$*" >&2; exit 2; }

# ---- environment checks -----------------------------------------------------------
[ -f "$S32DSC" ]        || fail "S32DS headless launcher not found: $S32DSC (set S32DS_HOME)"
[ -d "$PROJ_DIR" ]      || fail "project directory not found: $PROJ_DIR"
[ -f "$PROJ_DIR/.project" ] || fail "no .project in $PROJ_DIR"
command -v cygpath >/dev/null 2>&1 || fail "cygpath not found (run from Git Bash)"

# ---- temporary workspace (removed at exit unless KEEP_WS=1) -----------------------
WS_UNIX="$(mktemp -d)" || fail "mktemp failed"
WS_WIN="$(cygpath -m "$WS_UNIX")"
LOG="$WS_UNIX/build.log"
cleanup() {
    if [ "${KEEP_WS:-0}" != "1" ]; then
        rm -rf "$WS_UNIX" 2>/dev/null || true
    else
        log "workspace kept: $WS_UNIX"
    fi
}
trap cleanup EXIT

# Headless import needs a file: URI with a Windows drive path.
PROJ_URI="file:/$(cygpath -m "$PROJ_DIR")"

if [ "$MODE" = "clean" ]; then
    BUILD_OPT=(-cleanBuild "$PROJ_NAME/$CONFIG")
else
    BUILD_OPT=(-build "$PROJ_NAME/$CONFIG")
fi

log "project : $PROJ_DIR"
log "config  : $CONFIG ($MODE build)"
log "toolchain: $TC_BIN"
log "S32DS    : $S32DS_HOME"

# ---- build ------------------------------------------------------------------------
START="$(date +%s)"
(
    cd "$S32DS_HOME/eclipse" || exit 2
    timeout 1200 ./s32dsc.exe -nosplash \
        -data "$WS_WIN" \
        -application org.eclipse.cdt.managedbuilder.core.headlessbuild \
        -import "$PROJ_URI" \
        "${BUILD_OPT[@]}" \
        > "$LOG" 2>&1
)
RC=$?
END="$(date +%s)"

# The manifest "Duplicate identifier" lines come from the S32DS installation and are
# harmless; the build result is the authority.
RESULT_LINE="$(grep -E 'Build (Finished|Failed)\.' "$LOG" | tail -1)"

if [ $RC -eq 124 ]; then
    log "build timed out after 1200 s"
    grep -v 'manifest file error' "$LOG" | tail -20
    exit 1
fi

if [ -z "$RESULT_LINE" ]; then
    log "no build result found in the S32DS log (rc=$RC)"
    grep -v 'manifest file error' "$LOG" | tail -30
    exit 1
fi

log "S32DS  : $RESULT_LINE  ($((END - START)) s)"

if ! printf '%s\n' "$RESULT_LINE" | grep -q 'Build Finished\. 0 errors'; then
    log "build FAILED. Errors (first 30):"
    grep -v 'manifest file error' "$LOG" | grep -E 'error|undefined|Error' | head -30
    exit 1
fi

[ -f "$ELF" ] || { log "build reported success but $ELF is missing"; exit 1; }

# ---- post-build checks ----------------------------------------------------------------
log "image   : $ELF"
if [ -x "$SIZE_TOOL" ]; then
    "$SIZE_TOOL" "$ELF" | sed 's/^/           /'
fi

# Flash configuration field must be at 0x400 and FSEC (0x40C) must be 0xFE (unsecure).
# objdump line "0400 w0 w1 w2 w3": w3 covers 0x40C..0x40F (FSEC, FOPT, FEPROT, FDPROT).
if [ -x "$OBJDUMP_TOOL" ]; then
    FCF_W3="$("$OBJDUMP_TOOL" -s -j .flash_config "$ELF" 2>/dev/null | awk '/^ 0400/ {print $5}')"
    if [ "$FCF_W3" = "feffffff" ]; then
        log "FCF     : FSEC = 0xFE (unsecure), field at 0x400 OK"
    else
        log "FCF     : WARNING unexpected FCF word at 0x40C: '$FCF_W3' (expected feffffff)"
        exit 1
    fi
fi

log "OK"
exit 0
