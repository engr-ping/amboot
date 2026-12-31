/*
 * amboot (auto mcu bootloader) HAL - watchdog.
 *
 * hal_wdog_disable() is the only call allowed on the PBL normal boot path: the
 * watchdog is enabled out of reset and must be turned off before the boot
 * window.  hal_wdog_init() configures it in flash mode only.
 */
#ifndef HAL_WDOG_H
#define HAL_WDOG_H

void hal_wdog_disable(void);
void hal_wdog_init(void);
void hal_wdog_feed(void);

#endif /* HAL_WDOG_H */
