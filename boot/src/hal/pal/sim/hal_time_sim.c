/*
 * amboot (auto mcu bootloader) - simulated millisecond time base.
 */
#include "hal/hal_time.h"
#include "sim_board.h"

static uint32_t s_ms;
static uint32_t s_time_init_count;

void hal_time_init(void)
{
    s_time_init_count++;
}

uint32_t hal_time_get_ms(void)
{
    return s_ms;
}

uint32_t hal_time_get_ticks(void)
{
    return s_ms;
}

void hal_time_delay_ms(uint32_t ms)
{
    s_ms += ms;
}

static uint32_t s_busy_ms_total;

void hal_busy_delay_ms(uint32_t ms)
{
    s_busy_ms_total += ms;
}

uint32_t sim_get_busy_delay_ms(void)
{
    return s_busy_ms_total;
}

void sim_time_advance(uint32_t ms)
{
    s_ms += ms;
}

uint32_t sim_get_time_init_count(void)
{
    return s_time_init_count;
}
