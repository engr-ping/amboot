/*
 * Linker script for S32K144 Bootloader
 * Flash: 32 KB @ 0x00000000
 * RAM:   64 KB  @ 0x1FFF0000
 */

/* Entry point */
ENTRY(Reset_Handler)

/* Memory regions */
MEMORY
{
    FLASH (rx)  : ORIGIN = 0x00000000, LENGTH = 32K
    RAM   (rwx) : ORIGIN = 0x1FFF0000, LENGTH = 64K
}

/* Top of stack (end of RAM) */
_estack = ORIGIN(RAM) + LENGTH(RAM);

/* Boot flag in last word of RAM */
__boot_flag_addr = 0x1FFFFFFC;

/* Section definitions */
SECTIONS
{
    /* Interrupt vector table — must be at start of flash */
    .isr_vector :
    {
        . = ALIGN(4);
        KEEP(*(.isr_vector))
        . = ALIGN(4);
    } > FLASH

    /* S32K144 Flash Configuration Field at 0x0000_0400
     * Contains FSEC, FOPT, FPROT, FEPROT, FDPROT, backdoor key
     * Must be explicitly placed; FSEC=0xFE means unsecured
     */
    .flash_config 0x00000400 :
    {
        KEEP(*(.flash_config))
    } > FLASH

    /* Code and read-only data */
    .text :
    {
        . = ALIGN(4);
        *(.text*)
        *(.rodata*)
        *(.rodata)
        . = ALIGN(4);
        _etext = .;
    } > FLASH

    /* Initialized data section — loaded from FLASH, runs in RAM */
    _sidata = LOADADDR(.data);

    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT > FLASH

    /* Uninitialized data section (zeroed by startup) */
    .bss :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM

    /* End of used RAM */
    _end = .;
    end = _end;

    /* Discard unnecessary sections */
    /DISCARD/ :
    {
        *(.comment)
        *(.note*)
        *(.ARM*)
    }
}
