/*
 * aboot - S32K144 interrupt controller setup (flash mode only).
 *
 * The boot protocol uses a polling transport; no peripheral interrupt is
 * enabled.  Keep global interrupts masked while in the flash-mode loop.
 */
#include "hal/hal_irq.h"

void hal_irq_init(void)
{
    __asm__ volatile ("cpsid i" ::: "memory");
}
