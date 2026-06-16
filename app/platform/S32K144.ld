/*
 * Linker script for NXP S32K144
 * Flash: 512 KB @ 0x00000000
 * RAM:   64 KB  @ 0x1FFF0000
 */

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x00000000, LENGTH = 512K
    RAM   (rwx) : ORIGIN = 0x1FFF0000, LENGTH = 64K
}

ENTRY(Reset_Handler)

/* Top of stack = end of RAM */
_estack = ORIGIN(RAM) + LENGTH(RAM);

/* Minimum heap/stack sizes for newlib */
_min_heap_size  = 0x200;
_min_stack_size = 0x400;

SECTIONS
{
    /* Vector table and code in FLASH */
    .text :
    {
        KEEP(*(.isr_vector))
        *(.text*)
        *(.rodata*)
        *(.rodata.*)
        _etext = .;
    } > FLASH

    /* Initialized data: stored in FLASH, copied to RAM at startup */
    _sidata = LOADADDR(.data);
    .data :
    {
        _sdata = .;
        *(.data*)
        _edata = .;
    } > RAM AT > FLASH

    /* Uninitialized data (zeroed at startup) */
    .bss :
    {
        _sbss = .;
        *(.bss*)
        *(COMMON)
        _ebss = .;
    } > RAM

    /* Stack overflow check marker — newlib sbrk needs 'end' (no underscore) */
    _end = .;
    end = _end;
}
