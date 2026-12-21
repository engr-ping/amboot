/*
 * aboot - S32K144 RAM-resident SBL entry point.
 *
 * The PBL loads this image into SRAM_L and jumps to its vector table.  The
 * SBL runs from RAM and enters the same flash-mode implementation as the PBL;
 * boot_flash_mode_init() is the single place that reinitialises the clock,
 * pin mux, communication (CAN) and watchdog peripherals.
 */
#include "aboot/boot_main.h"
#include "aboot/compiler.h"

ABOOT_NORETURN void sbl_main(void);

ABOOT_NORETURN void sbl_main(void)
{
    boot_flash_mode_init();
    boot_flash_mode_loop();

    for (;;) {
        /* Defensive: boot_flash_mode_loop() never returns. */
    }
}
