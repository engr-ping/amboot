#ifndef HAL_TIMER_H
#define HAL_TIMER_H

#include <stdint.h>

int  hal_timer_init(void);
int  hal_timer_deinit(void);
uint32_t hal_timer_get_ms(void);
void hal_timer_delay_ms(uint32_t ms);

#endif /* HAL_TIMER_H */
