/*
 * aboot - S32K144 SBL (Secondary Boot Loader) linker script.
 *
 * The SBL is loaded into SRAM_L by the PBL and executed from RAM so that
 * P-Flash erase/program operations do not conflict with instruction fetch.
 *
 * Memory layout:
 *   SBL      0x1FFF8000 .. 0x1FFFBFFF (16 KB SRAM_L execution window)
 *   BOOT_MGR 0x20000000 .. 0x2000003F  (64 B shared retention area, NOLOAD)
 *   RAM_U    0x20000040 .. 0x20007FFF  (stack top 0x20008000, symbol only)
 *
 * .data has no AT region, so its LMA equals its VMA and the initialized data
 * is part of the flat RAM image loaded by the PBL.  The NOLOAD .boot_mgr
 * section occupies no space in the binary and does not stretch the image to
 * 0x20000000.
 */
ENTRY(Reset_Handler)

MEMORY
{
    SBL      (rwx) : ORIGIN = 0x1FFF8000, LENGTH = 0x00004000
    BOOT_MGR (rw)  : ORIGIN = 0x20000000, LENGTH = 0x00000040
    RAM_U    (rw)  : ORIGIN = 0x20000040, LENGTH = 0x00007FC0
}

/* Initial stack pointer: top of SRAM_U. */
_estack = ORIGIN(RAM_U) + LENGTH(RAM_U);

SECTIONS
{
    .isr_vector :
    {
        KEEP(*(.isr_vector))
    } > SBL

    .text :
    {
        *(.text)
        *(.text.*)
        *(.gnu.linkonce.t.*)
        KEEP(*(.init))
        KEEP(*(.fini))
        . = ALIGN(4);
    } > SBL

    .rodata :
    {
        *(.rodata)
        *(.rodata.*)
        *(.gnu.linkonce.r.*)
        . = ALIGN(4);
    } > SBL

    /* LMA == VMA: the flat SBL image already carries initialized data. */
    _sidata = LOADADDR(.data);

    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data)
        *(.data.*)
        *(.mcal_data.*)
        *(.gnu.linkonce.d.*)
        . = ALIGN(4);
        _edata = .;
    } > SBL

    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.bss)
        *(.bss.*)
        *(.mcal_bss.*)
        *(.mcal_bss_no_cacheable.*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > SBL

    /* Shared with PBL/App; no binary contents and no load address. */
    .boot_mgr (NOLOAD) :
    {
        KEEP(*(.boot_mgr))
    } > BOOT_MGR
}
