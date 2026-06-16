#include "hal/hal_can.h"
#include <string.h>
#include <stdio.h>

#define RX_QUEUE_SIZE   64u

static can_bitrate_config_t sim_can_config;
static struct {
    can_frame_t frames[RX_QUEUE_SIZE];
    volatile uint16_t head;
    volatile uint16_t tail;
} rx_queue;

int hal_can_init(const can_bitrate_config_t *config)
{
    if (config) sim_can_config = *config;
    memset(&rx_queue, 0, sizeof(rx_queue));
    printf("[SIM-CAN] init: nominal=%u data=%u fd=%u\n",
           sim_can_config.nominal_bitrate,
           sim_can_config.data_bitrate,
           sim_can_config.fd_mode);
    return 0;
}

int hal_can_deinit(void)
{
    printf("[SIM-CAN] deinit\n");
    return 0;
}

int hal_can_send(const can_frame_t *frame, uint32_t timeout_ms)
{
    (void)timeout_ms;
    const char *type_str = "CL";
    if (frame->type == CAN_FRAME_FD_NO_BRS)   type_str = "FD";
    if (frame->type == CAN_FRAME_FD_WITH_BRS) type_str = "FD+BRS";
    printf("[SIM-CAN] TX: id=0x%03X %s dlc=%u\n", frame->id, type_str, frame->dlc);
    uint16_t next = (rx_queue.head + 1u) % RX_QUEUE_SIZE;
    if (next != rx_queue.tail) {
        rx_queue.frames[rx_queue.head] = *frame;
        rx_queue.head = next;
    }
    return 0;
}

int hal_can_recv(can_frame_t *frame, uint32_t timeout_ms)
{
    (void)timeout_ms;
    if (rx_queue.head == rx_queue.tail) return -1;
    *frame = rx_queue.frames[rx_queue.tail];
    rx_queue.tail = (rx_queue.tail + 1u) % RX_QUEUE_SIZE;
    return 0;
}

int hal_can_set_filter(uint32_t id, uint32_t mask, uint8_t extended)
{
    (void)id; (void)mask; (void)extended;
    return 0;
}

void sim_can_inject(const can_frame_t *frame)
{
    uint16_t next = (rx_queue.head + 1u) % RX_QUEUE_SIZE;
    if (next != rx_queue.tail) {
        rx_queue.frames[rx_queue.head] = *frame;
        rx_queue.head = next;
    }
}
