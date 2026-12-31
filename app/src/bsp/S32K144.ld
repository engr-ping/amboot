/*
 * Linker script for NXP S32K144 standalone application image (legacy helper).
 * Prefer S32K144_App.ld for amboot (auto mcu bootloader) APP0 slot images.
 * Flash: APP0 384 KB @ 0x0000C000, excluding the last validity phrase
 * RAM:   SRAM_U 32 KB @ 0x20000000 (first 64 B reserved for BootManager)
 */

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x0000C000, LENGTH = 0x00060000 - 8
    RAM   (rwx) : ORIGIN = 0x20000040, LENGTH = 0x00007FC0
    BOOT_MGR (rw) : ORIGIN = 0x20000000, LENGTH = 0x00000040
}

ENTRY(Reset_Handler)

/* Top of stack = end of SRAM_U */
_estack = ORIGIN(RAM) + LENGTH(RAM);
_min_heap_size  = 0x200;
_min_stack_size = 0x400;

SECTIONS
{
    .isr_vector :
    {
        KEEP(*(.isr_vector))
    } > FLASH

    .text :
    {
        *(.text*)
        *(.rodata*)
        *(.rodata.*)
        _etext = .;
    } > FLASH

    _sidata = LOADADDR(.data);
    .data :
    {
        _sdata = .;
        *(.data*)
        _edata = .;
    } > RAM AT > FLASH

    .bss (NOLOAD) :
    {
        _sbss = .;
        *(.bss*)
        *(COMMON)
        _ebss = .;
    } > RAM

    .boot_mgr (NOLOAD) :
    {
        KEEP(*(.boot_mgr))
    } > BOOT_MGR

    _end = .;
    end = _end;
}
