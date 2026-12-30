/*
 * amboot (auto mcu bootloader) - S32K144 application example linker script (APP0 slot).
 *
 * The APP0 payload is linked at 0x0000C000. JTAG also installs the PBL and
 * the validity phrase. It shares the 64-byte BootManager reservation at
 * 0x20000000 with the PBL (NOLOAD, not cleared by startup) and uses SRAM_U
 * after the BootManager for its .data/.bss/stack.
 *
 * Memory layout (matches boot/common/include/amboot/ambootcfg_s32k144.h):
 *   PBL      0x00000000 .. 0x0000BFFF (embedded binary)
 *   FLASH    0x0000C000 .. 0x0006BFFF (APP0, 384 KB)
 *   BOOT_MGR 0x20000000 .. 0x2000003F (64 B shared retention area, NOLOAD)
 *   RAM      0x20000040 .. 0x20007FFF (SRAM_U after BootManager, stack top 0x20008000)
 *
 * The last 8 bytes of the slot are reserved for the BootManager/valid-magic
 * phrase written by the SBL ( {0xFFFFFFFF, 0x55AA55AA} at slot_end - 8 ).
 */
ENTRY(Reset_Handler)

MEMORY
{
    PBL      (rx)  : ORIGIN = 0x00000000, LENGTH = 0x0000C000
    FLASH    (rx)  : ORIGIN = 0x0000C000, LENGTH = 0x00060000 - 8
    VALIDITY (r)   : ORIGIN = ORIGIN(FLASH) + LENGTH(FLASH), LENGTH = 8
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
    .bootloader :
    {
        KEEP(*(.bootloader))
    } > PBL
    ASSERT(SIZEOF(.bootloader) >= 0x410, "Missing PBL vectors or flash configuration")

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
        *(.mcal_text*)
        *(.mcal_const*)
        *(.mcal_config*)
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
        *(.mcal_data*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT > FLASH

    /* Uninitialized data (zeroed at startup). */
    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.bss*)
        *(.mcal_bss*)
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

    .app_validity :
    {
        _app_validity_phrase = .;
        KEEP(*(.app_validity))
    } > VALIDITY
    ASSERT(SIZEOF(.app_validity) == 8, "Invalid APP0 validity phrase")
    ASSERT(LOADADDR(.data) + SIZEOF(.data) <= _app_validity_phrase,
           "App image exceeds APP0 slot minus validity phrase area")
}
