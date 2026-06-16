#include "hal/hal_timer.h"
#include <time.h>
#include <unistd.h>

static uint32_t sim_start_ms = 0;

int hal_timer_init(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    sim_start_ms = (uint32_t)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
    return 0;
}

int hal_timer_deinit(void)
{
    return 0;
}

uint32_t hal_timer_get_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    uint32_t now = (uint32_t)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
    return now - sim_start_ms;
}

void hal_timer_delay_ms(uint32_t ms)
{
    usleep(ms * 1000);
}
