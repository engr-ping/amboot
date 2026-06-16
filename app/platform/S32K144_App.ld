/*
 * Linker script for NXP S32K144 Application (with embedded bootloader)
 * Flash layout:
 *   0x00000000 - 0x000003FF : Bootloader vector table + code (before flash config)
 *   0x00000400 - 0x0000040F : S32K144 Flash Configuration Field (FSEC, FOPT, etc.)
 *   0x00000410 - 0x00007FFF : Bootloader rest of code + padding to 32KB
 *   0x00008000 - 0x0007FFFF : Application (480 KB)
 * RAM: 64 KB @ 0x1FFF0000
 */

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x00000000, LENGTH = 512K
    RAM   (rwx) : ORIGIN = 0x1FFF0000, LENGTH = 64K
}

ENTRY(Reset_Handler)

_estack = ORIGIN(RAM) + LENGTH(RAM);

_min_heap_size  = 0x200;
_min_stack_size = 0x400;

SECTIONS
{
    /* Bootloader image at start of flash (0x00000000)
     * Contains the bootloader binary embedded via bin2c
     * Must not overlap with flash config field at 0x400
     */
    .bootloader :
    {
        . = ALIGN(4);
        KEEP(*(.bootloader))
        . = ALIGN(4);
    } > FLASH

    /* S32K144 Flash Configuration Field at 0x0000_0400
     * Contains FSEC, FOPT, FPROT, FEPROT, FDPROT, backdoor key
     * FSEC=0xFE means unsecured
     */
    .flash_config 0x00000400 :
    {
        KEEP(*(.flash_config))
    } > FLASH

    /* Pad bootloader region to 32KB boundary (0x8000) */
    .bootloader_pad 0x00008000 :
    {
        . = ORIGIN(FLASH) + 0x8000;
    } > FLASH

    /* Application interrupt vector table at 0x8000 */
    .isr_vector 0x00008000 :
    {
        . = ALIGN(4);
        KEEP(*(.isr_vector))
        . = ALIGN(4);
    } > FLASH

    /* Code and read-only data */
    .text :
    {
        . = ALIGN(4);
        *(.text*)
        *(.rodata*)
        *(.rodata.*)
        *(.init)
        *(.fini)
        *(.ARM.exidx*)
        . = ALIGN(4);
        _etext = .;
    } > FLASH

    /* Initialized data: stored in FLASH, copied to RAM at startup */
    _sidata = LOADADDR(.data);
    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT > FLASH

    /* Uninitialized data (zeroed at startup) */
    .bss :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM

    /* Bootloader app validity words at the end of the app region.
     * 0x0007FFF8: CRC placeholder (bootloader CRC check is currently disabled)
     * 0x0007FFFC: magic 0xDEADBEEF consumed by ../carboot
     */
    .app_validity 0x0007FFF8 :
    {
        KEEP(*(.app_validity))
    } > FLASH

    _end = .;
    end = _end;
}
