#include "hal/hal_can.h"
#include <string.h>

static can_bitrate_config_t sim_can_config;

int hal_can_init(const can_bitrate_config_t *config)
{
    if (config) {
        sim_can_config = *config;
    }
    return 0;
}

int hal_can_send(const can_frame_t *frame, uint32_t timeout_ms)
{
    (void)frame;
    (void)timeout_ms;
    return 0;
}

int hal_can_recv(can_frame_t *frame, uint32_t timeout_ms)
{
    (void)frame;
    (void)timeout_ms;
    return -1;
}

int hal_can_set_filter(uint32_t id, uint32_t mask, uint8_t extended)
{
    (void)id;
    (void)mask;
    (void)extended;
    return 0;
}
