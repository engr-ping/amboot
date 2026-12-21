/*
 * aboot - S32K144 application example linker script (APP0 slot).
 *
 * The application is a standalone image linked at APP0 base 0x00008000 and
 * loaded by the RAM SBL.  It shares the 64-byte BootManager reservation at
 * 0x20000000 with the PBL (NOLOAD, not cleared by startup) and uses SRAM_U
 * after the BootManager for its .data/.bss/stack.
 *
 * Memory layout (matches aboot/include/aboot/aboot_config_s32k144.h):
 *   FLASH    0x00008000 .. 0x0002FFFF (APP0, 160 KB)
 *   BOOT_MGR 0x20000000 .. 0x2000003F (64 B shared retention area, NOLOAD)
 *   RAM      0x20000040 .. 0x20007FFF (SRAM_U after BootManager, stack top 0x20008000)
 *
 * The last 8 bytes of the slot are reserved for the BootManager/valid-magic
 * phrase written by the SBL ( {0xFFFFFFFF, 0x55AA55AA} at slot_end - 8 ).
 */
ENTRY(Reset_Handler)

MEMORY
{
    FLASH    (rx)  : ORIGIN = 0x00008000, LENGTH = 0x00028000
    RAM      (rwx) : ORIGIN = 0x20000040, LENGTH = 0x00007FC0
    BOOT_MGR (rw)  : ORIGIN = 0x20000000, LENGTH = 0x00000040
}

/* Application vector table base (written to SCB->VTOR by startup). */
_app_base = ORIGIN(FLASH);

/* Top of stack = end of SRAM_U (after BootManager). */
_estack = ORIGIN(RAM) + LENGTH(RAM);

_min_heap_size  = 0x200;
_min_stack_size = 0x400;

SECTIONS
{
    .isr_vector :
    {
        . = ALIGN(4);
        KEEP(*(.isr_vector))
        . = ALIGN(4);
    } > FLASH

    .text :
    {
        . = ALIGN(4);
        *(.text*)
        *(.rodata*)
        *(.rodata.*)
        KEEP(*(.init))
        KEEP(*(.fini))
        *(.ARM.exidx*)
        . = ALIGN(4);
        _etext = .;
    } > FLASH

    /* Initialized data: linked for RAM, stored in Flash and copied at startup. */
    _sidata = LOADADDR(.data);
    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT > FLASH

    /* Uninitialized data (zeroed at startup). */
    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM

    /* Shared with the PBL; NOLOAD and excluded from startup clearing. */
    .boot_mgr (NOLOAD) :
    {
        KEEP(*(.boot_mgr))
    } > BOOT_MGR

    _end = .;
    end = _end;

    /* Keep the final 8 bytes free for the SBL validity magic phrase. */
    _app_validity_phrase = ORIGIN(FLASH) + LENGTH(FLASH) - 8;
    ASSERT(_etext <= _app_validity_phrase,
           "App image exceeds APP0 slot minus validity phrase area")
}
