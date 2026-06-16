#ifndef HAL_SYSTEM_H
#define HAL_SYSTEM_H

void hal_system_reset(void);
void hal_system_disable_irq(void);
void hal_system_enable_irq(void);
void hal_system_disable_wdog(void);

#endif /* HAL_SYSTEM_H */
