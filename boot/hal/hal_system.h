/*
 * aboot HAL - CPU core and system control.
 */
#ifndef HAL_SYSTEM_H
#define HAL_SYSTEM_H

#include <stdint.h>
#include "aboot/compiler.h"

void hal_disable_irq(void);
void hal_enable_irq(void);
void hal_set_vtor(uint32_t base);
void hal_set_msp(uint32_t msp);
void hal_branch_to(uint32_t pc) ABOOT_NORETURN;
void hal_system_reset(void) ABOOT_NORETURN;
void hal_dmb(void);
void hal_isb(void);

/* Configure SRAM retention before a soft reset.  Must be safe to call from
 * the normal boot path; it touches only the SIM retention control bits. */
void hal_retention_prepare(void);

#endif /* HAL_SYSTEM_H */
