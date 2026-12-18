/*
 * aboot - S32K144 application example linker script (APP0 slot).
 *
 * Memory layout:
 *   FLASH    0x00008000 .. 0x0002FFFF  (APP0, 160 KB)
 *   BOOT_MGR 0x20000000 .. 0x2000003F  (64 B shared retention area, NOLOAD)
 *   RAM      0x20000040 .. 0x20007FFF  (SRAM_U after BootManager, stack top 0x20008000)
 *
 * The application must reserve the same BOOT_MGR region as the PBL.  The
 * .boot_mgr output section is NOLOAD so it occupies no space in the binary
 * image and does not create a gap between FLASH and RAM contents.
 */
ENTRY(Reset_Handler)

MEMORY
{
    FLASH    (rx)  : ORIGIN = 0x00008000, LENGTH = 0x00028000
    RAM      (rwx) : ORIGIN = 0x20000040, LENGTH = 0x00007FC0
    BOOT_MGR (rw)  : ORIGIN = 0x20000000, LENGTH = 0x00000040
}

/* Application vector table base (used by startup to program SCB->VTOR). */
_app_base = ORIGIN(FLASH);

/* Initial stack pointer: top of SRAM_U. */
_estack = ORIGIN(RAM) + LENGTH(RAM);

SECTIONS
{
    .isr_vector :
    {
        KEEP(*(.isr_vector))
    } > FLASH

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
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM

    /* Shared with the PBL; no binary contents and no load address. */
    .boot_mgr (NOLOAD) :
    {
        KEEP(*(.boot_mgr))
    } > BOOT_MGR
}
