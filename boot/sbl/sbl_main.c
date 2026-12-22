/*
 * aboot - S32K144 RAM-resident SBL entry point.
 *
 * The PBL loads this image into SRAM_L and jumps to its vector table.  The
 * SBL carries only the P-Flash capability (hal_flash_fls on the RTD FTFC
 * driver) and the BootTable.  It links no CAN, clock, pin mux, protocol,
 * watchdog or interrupt code.
 */
#include "aboot/compiler.h"
#include "hal/hal_flash.h"

ABOOT_NORETURN void sbl_main(void);

ABOOT_NORETURN void sbl_main(void)
{
    (void)hal_flash_init();

    /* Placeholder: the sbl_api function table is not implemented yet.  Until
     * it is, the SBL idles here after the flash driver is initialised. */
    for (;;) {
    }
}
