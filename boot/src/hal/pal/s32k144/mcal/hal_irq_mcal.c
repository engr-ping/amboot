/*
 * amboot (auto mcu bootloader) - S32K144 interrupt setup (flash mode only).
 *
 * The boot protocol is polling-only and enables no peripheral interrupt.
 * IntCtrl_Ip_Init() is deliberately not called: the generated IntCtrl
 * configuration (generate/src/IntCtrl_Ip_Cfg.c) enables CAN0_ORed_0_15_MB_IRQn,
 * which must not be enabled in the PBL.  Global interrupts stay masked.
 */
#include "hal/hal_irq.h"
#include "hal/hal_system.h"

void hal_irq_init(void)
{
    hal_disable_irq();
}
