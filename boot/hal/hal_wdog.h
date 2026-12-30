/*
 * amboot (auto mcu bootloader) HAL - watchdog.  Called only in flash mode.
 */
#ifndef HAL_WDOG_H
#define HAL_WDOG_H

void hal_wdog_init(void);
void hal_wdog_feed(void);

#endif /* HAL_WDOG_H */
