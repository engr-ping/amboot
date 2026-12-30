/*
 * amboot (auto mcu bootloader) - S32K144 SBL (Secondary Boot Loader) linker script.
 *
 * The SBL is a flash driver package loaded into SRAM_L by the PBL and called
 * through the function table at the image start (architecture §9).  It has no
 * vector table, no reset handler and no main(); the PBL never jumps into it.
 *
 * Memory layout:
 *   SBL      0x1FFF8000 .. 0x1FFFBFFF (16 KB SRAM_L execution window)
 *   BOOT_MGR 0x20000000 .. 0x2000003F  (64 B shared retention area, NOLOAD)
 *   RAM_U    0x20000040 .. 0x20007FFF  (not used by the SBL)
 *
 * Image contents (what the PBL downloads, _sbl_image_size bytes):
 *   .sbl_api  function table header + entries (first)
 *   .text/.rodata/.data  flat: .data has no AT region, LMA == VMA
 * .bss is NOLOAD and is cleared by sbl_init() when the PBL calls it.
 */
ENTRY(g_sbl_api)

MEMORY
{
    SBL      (rwx) : ORIGIN = 0x1FFF8000, LENGTH = 0x00004000
    BOOT_MGR (rw)  : ORIGIN = 0x20000000, LENGTH = 0x00000040
    RAM_U    (rw)  : ORIGIN = 0x20000040, LENGTH = 0x00007FC0
}

SECTIONS
{
    .sbl_api :
    {
        KEEP(*(.sbl_api))
    } > SBL
    ASSERT(SIZEOF(.sbl_api) == 48, "SBL v2 API layout mismatch")

    .text :
    {
        *(.text)
        *(.text.*)
        *(.mcal_text*)
        *(.gnu.linkonce.t.*)
        KEEP(*(.init))
        KEEP(*(.fini))
        . = ALIGN(4);
    } > SBL

    .rodata :
    {
        *(.rodata)
        *(.rodata.*)
        *(.mcal_const*)
        *(.mcal_config*)
        *(.gnu.linkonce.r.*)
        . = ALIGN(4);
    } > SBL

    /* LMA == VMA: the flat SBL image already carries initialized data. */
    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data)
        *(.data.*)
        *(.mcal_data*)
        *(.gnu.linkonce.d.*)
        . = ALIGN(4);
        _edata = .;
    } > SBL

    /* Image length the PBL must receive: everything up to the end of .data. */
    _sbl_image_size = ABSOLUTE(. - ORIGIN(SBL));

    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.bss)
        *(.bss.*)
        *(.mcal_bss*)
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
