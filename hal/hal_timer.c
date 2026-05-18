#include "hal/hal_timer.h"

__attribute__((weak)) int hal_timer_init(void)
{
    return 0;
}

__attribute__((weak)) uint32_t hal_timer_get_ms(void)
{
    return 0;
}

__attribute__((weak)) void hal_timer_delay_ms(uint32_t ms)
{
    (void)ms;
}
