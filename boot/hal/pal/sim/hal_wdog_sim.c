/*
 * amboot (auto mcu bootloader) - simulated watchdog.
 */
#include "hal/hal_wdog.h"
#include "sim_board.h"

static uint32_t s_wdog_init_count;
static uint32_t s_wdog_feed_count;

void hal_wdog_init(void)
{
    s_wdog_init_count++;
}

void hal_wdog_feed(void)
{
    s_wdog_feed_count++;
}

uint32_t sim_get_wdog_init_count(void)
{
    return s_wdog_init_count;
}
