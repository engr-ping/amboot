/*
 * amboot (auto mcu bootloader) HAL - clock tree.  Called only from the flash-mode entry point.
 */
#ifndef HAL_CLOCK_H
#define HAL_CLOCK_H

#include <stdint.h>

void hal_clock_init(void);
uint32_t hal_clock_get_cpu_hz(void);
uint32_t hal_clock_get_bus_hz(void);

#endif /* HAL_CLOCK_H */
