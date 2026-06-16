#include "hal/hal_can.h"

/* Stub — overridden by port implementation */
__attribute__((weak)) int hal_can_init(const can_bitrate_config_t *config)
{
    (void)config;
    return 0;
}

__attribute__((weak)) int hal_can_deinit(void)
{
    return 0;
}

__attribute__((weak)) int hal_can_send(const can_frame_t *frame, uint32_t timeout_ms)
{
    (void)frame;
    (void)timeout_ms;
    return 0;
}

__attribute__((weak)) int hal_can_recv(can_frame_t *frame, uint32_t timeout_ms)
{
    (void)frame;
    (void)timeout_ms;
    return -1;
}

__attribute__((weak)) int hal_can_set_filter(uint32_t id, uint32_t mask, uint8_t extended)
{
    (void)id;
    (void)mask;
    (void)extended;
    return 0;
}
