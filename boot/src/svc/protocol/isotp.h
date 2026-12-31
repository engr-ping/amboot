/*
 * amboot (auto mcu bootloader) - ISO 15765-2 transport (CAN classic and optional CAN FD).
 */
#ifndef AMBOOT_ISOTP_H
#define AMBOOT_ISOTP_H

#include <stdint.h>
#include <stdbool.h>
#include "amboot/ambootcfg.h"

typedef enum {
    ISOTP_RX_IDLE = 0,
    ISOTP_RX_IN_PROGRESS,
    ISOTP_RX_COMPLETE
} isotp_rx_state_t;

typedef struct {
    uint32_t rx_id;
    uint32_t tx_id;
    bool extended;
    bool fd;

    uint8_t rx_buf[AMBOOT_TP_BUFFER_SIZE];
    uint32_t rx_len;
    uint32_t rx_pos;
    uint8_t rx_sn;
    uint8_t rx_state;
    uint32_t rx_last_ms;
} isotp_channel_t;

void isotp_init(isotp_channel_t *channel,
                uint32_t rx_id,
                uint32_t tx_id,
                bool extended,
                bool fd);

void isotp_poll(isotp_channel_t *channel);
bool isotp_rx_ready(const isotp_channel_t *channel);
int isotp_recv(isotp_channel_t *channel,
               uint8_t *data,
               uint32_t *len,
               uint32_t timeout_ms);
int isotp_send(isotp_channel_t *channel,
               const uint8_t *data,
               uint32_t len,
               uint32_t timeout_ms);
void isotp_reset(isotp_channel_t *channel);

#endif /* AMBOOT_ISOTP_H */
