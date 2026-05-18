#include "uds/iso15765.h"
#include "hal/hal_timer.h"
#include "config/bootloader_config.h"
#include <string.h>

int tp_init(tp_channel_t *ch, uint8_t *tx_buf, uint32_t tx_buf_size,
            uint8_t *rx_buf, uint32_t rx_buf_size)
{
    memset(ch, 0, sizeof(*ch));
    ch->tx_buf      = tx_buf;
    ch->tx_buf_size = tx_buf_size;
    ch->rx_buf      = rx_buf;
    ch->rx_buf_size = rx_buf_size;
    ch->state       = TP_STATE_IDLE;
    return 0;
}

int tp_send(tp_channel_t *ch, const uint8_t *data, uint32_t len)
{
    (void)ch;
    (void)data;
    (void)len;
    /* TODO: Phase 2 — implement SF/FF/CF/FC state machine */
    return -1;
}

int tp_recv(tp_channel_t *ch, uint8_t *data, uint32_t *len, uint32_t timeout_ms)
{
    (void)ch;
    (void)data;
    (void)len;
    (void)timeout_ms;
    /* TODO: Phase 2 — implement multi-frame reception */
    return -1;
}

void tp_poll(tp_channel_t *ch)
{
    (void)ch;
    /* TODO: Phase 2 — timeout management, CF pacing */
}
