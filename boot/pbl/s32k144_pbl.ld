/*
 * amboot (auto mcu bootloader) - S32K144 PBL (Primary Boot Loader) linker script.
 *
 * Memory layout:
 *   FLASH    0x00000000 .. 0x0000BFFF  (48 KB PBL, first 4 KB sector untouched)
 *   BOOT_MGR 0x20000000 .. 0x2000003F  (64 B shared retention area, NOLOAD)
 *   RAM      0x20000040 .. 0x20007FFF  (SRAM_U after BootManager, stack top 0x20008000)
 *
 * The .boot_mgr output section is NOLOAD so it occupies no space in the
 * binary image and does not create a gap between FLASH and RAM contents.
 */
ENTRY(Reset_Handler)

MEMORY
{
    FLASH    (rx)  : ORIGIN = 0x00000000, LENGTH = 0x0000C000
    RAM      (rwx) : ORIGIN = 0x20000040, LENGTH = 0x00007FC0
    BOOT_MGR (rw)  : ORIGIN = 0x20000000, LENGTH = 0x00000040
}

/* Initial stack pointer: top of SRAM_U. */
_estack = ORIGIN(RAM) + LENGTH(RAM);

SECTIONS
{
    .isr_vector :
    {
        KEEP(*(.isr_vector))
    } > FLASH

    /* S32K144 flash configuration field at 0x400..0x40F (see startup_s32k144.S). */
    .flash_config :
    {
        KEEP(*(.flash_config))
    } > FLASH
    ASSERT(ADDR(.flash_config) == 0x00000400, "FCF must be at 0x400")
    ASSERT(SIZEOF(.flash_config) == 0x10, "FCF must be 16 bytes")

    .text :
    {
        *(.text)
        *(.text.*)
        *(.gnu.linkonce.t.*)
        KEEP(*(.init))
        KEEP(*(.fini))
        . = ALIGN(4);
    } > FLASH

    .rodata :
    {
        *(.rodata)
        *(.rodata.*)
        *(.gnu.linkonce.r.*)
        . = ALIGN(4);
    } > FLASH

    /* .data is linked for RAM but stored in FLASH and copied by startup. */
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
    } > RAM AT > FLASH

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
    } > RAM

    /* Shared with the application; no binary contents and no load address. */
    .boot_mgr (NOLOAD) :
    {
        KEEP(*(.boot_mgr))
    } > BOOT_MGR
}
