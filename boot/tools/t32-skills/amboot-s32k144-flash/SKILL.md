---
name: amboot-s32k144-flash
description: Use this skill to program and verify an  ELF (PBL, SBL or APP) on the S32K144 board through Lauterbach TRACE32. Covers flash programming over SWD, flash configuration field (FSEC) check, vector table check and full-image compare. Use for "flash amboot (auto mcu bootloader)", "verify flash", "burn the bootloader" or after rebuilding the `arm-pbl` CMake target.
license: "Apache-2.0"
metadata:
  version: "0.1.0"
---

# amboot S32K144 flash + verify

The script `scripts/flash_verify.cmm` is a strict-compatible TRACE32 PRACTICE script
(`"strict": true`). Run it through `trace32_run_script` with `skill_name`
`amboot-s32k144-flash` and `script_name` `flash_verify`.

## Arguments (all strings)

| name | required | meaning | example |
|---|---|---|---|
| `image` | yes | absolute path of the `.elf` to program | `D:/.../amboot/boot/build/arm/amboot-pbl.elf` |
| `vtor` | no | vector table base of the image (default `0x0`) | `0x0` for PBL, `0xC000` for APP0 |
| `range` | no | flash range to erase/program (default `0x0--0x7FFFF`) | `0xC000--0x6BFFF` for APP0 |
| `noprog` | no | `"1"` = verify only, no programming (default `"0"`) | `"1"` |

Example: `{ "image": "D:/500-project/101-pesionProject/amboot/boot/build/arm/amboot-pbl.elf", "noprog": "1" }`

## What it checks

1. Flash configuration field `0x400..0x40F`: backdoor key, PFPROT, **FSEC = 0xFE (unsecure)**, **FOPT = 0x7F (P-Flash boot)**, FEPROT, FDPROT.
2. Vector table at `vtor`: initial SP `0x20008000`, reset vector = `Reset_Handler | 1`.
3. Full-image compare with `Data.LOAD /DIFF`. Read the AREA window: no difference lines = pass.

## Rules

- Only sectors touched by the image are erased (no `/Erase`), so sector 0 (PBL + FCF) survives an APP flash.
- Mass erase is not offered. It erases the PBL and the FCF, and an erased FSEC (0xFF) can lock the MCU.
- Do not run `DO`, `OS.*` or other commands from arguments; the script only uses them as data.
- Check the result line `=== PASS ... ===` or `=== FAIL ... ===` before reporting success.

## Preconditions

- TRACE32 PowerView is running with the S32K144 configuration and the Remote API enabled.
- Debug cable connected to J14 (SWD), no other debugger session.
- The ELF was built for the same memory layout (`boot/src/bsp/pbl/s32k144_pbl.ld`, `app/src/bsp/S32K144_App.ld`).
