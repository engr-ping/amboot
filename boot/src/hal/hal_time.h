/*
 * amboot (auto mcu bootloader) HAL - millisecond time base.  Initialised only in flash mode.
 */
#ifndef HAL_TIME_H
#define HAL_TIME_H

#include <stdint.h>

void hal_time_init(void);
uint32_t hal_time_get_ms(void);
uint32_t hal_time_get_ticks(void);
void hal_time_delay_ms(uint32_t ms);

/* Core-only busy wait for the start-up window.  Uses the Cortex-M DWT cycle
 * counter and the reset clock (AMBOOT_BOOT_RESET_CLOCK_HZ).  It needs no time
 * base and touches no chip peripheral, so it is allowed before flash mode. */
void hal_busy_delay_ms(uint32_t ms);

#endif /* HAL_TIME_H */
