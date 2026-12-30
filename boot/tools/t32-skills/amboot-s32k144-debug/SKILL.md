---
name: amboot-s32k144-debug
description: Debug helpers for  on the S32K144 through Lauterbach TRACE32. Sets on-chip (hardware) breakpoints usable in P-Flash, where software breakpoints fail. Use together with lauterbach-trace32-debug-basic when debugging the PBL, SBL or APP.
license: "Apache-2.0"
metadata:
  version: "0.1.0"
---

# amboot (auto mcu bootloader) S32K144 debug helpers

## Scripts

- `set_onchip_break.cmm` (strict): arguments `address` (symbol or absolute address).
  Sets `Break.Set <address> /Onchip` and lists the breakpoints.
  Example: `{ "address": "boot_main" }`

## Rules

- Code in P-Flash must use on-chip breakpoints. `mem_set_breakpoint` (software, `/Program`)
  fails with a bus error because it writes into flash. Use this skill's script instead.
- Cortex-M4 on S32K144 has a small number of FPB comparators; remove unused breakpoints first
  with `lauterbach-trace32-debug-basic` `mem_clear_breakpoints`.
- After a debugger reset the BootROM may own the PC. Use `amboot-s32k144-flash` (it sets PC/SP to
  Reset_Handler and the image vector table) before running.
