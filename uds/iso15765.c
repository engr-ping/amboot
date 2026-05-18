#include "uds/iso15765.h"
#include "hal/hal_can.h"
#include "hal/hal_timer.h"
#include "config/bootloader_config.h"
#include <string.h>

/* ── DLC to data length mapping for CAN-FD ── */
static uint8_t dlc_to_len(uint8_t dlc)
{
    if (dlc <= 8)  return dlc;
    if (dlc == 9)  return 12;
    if (dlc == 10) return 16;
    if (dlc == 11) return 20;
    if (dlc == 12) return 24;
    if (dlc == 13) return 32;
    if (dlc == 14) return 48;
    if (dlc == 15) return 64;
    return 0;
}

static uint8_t len_to_dlc(uint8_t len)
{
    if (len <= 8)  return len;
    if (len <= 12) return 9;
    if (len <= 16) return 10;
    if (len <= 20) return 11;
    if (len <= 24) return 12;
    if (len <= 32) return 13;
    if (len <= 48) return 14;
    return 15;
}

/* ── Helpers ── */
static uint8_t ext_addr_len(uint8_t addr_mode)
{
    return (addr_mode == TP_ADDR_EXTENDED) ? 1u : 0u;
}

/* ── TX path ── */
static int tp_send_sf(tp_channel_t *ch, const uint8_t *data, uint32_t len)
{
    can_frame_t frame;
    uint8_t addr_bytes = ext_addr_len(ch->addr);

    if (len + addr_bytes + 1u > 8u) {
        /* Need CAN-FD SF */
#if (CANFD_ENABLED == 1)
        if (len + addr_bytes + 2u > 64u) return -1;
        frame.type = CAN_FRAME_FD_WITH_BRS;
        frame.dlc  = len_to_dlc((uint8_t)(len + addr_bytes + 2u));
#else
        return -1; /* Classic CAN cannot carry >7 byte SF */
#endif
    } else {
        frame.type = CAN_FRAME_CLASSIC;
        frame.dlc  = (uint8_t)(len + addr_bytes + 1u);
    }

    frame.id      = ch->tx_id;
    frame.extended = 0;

    uint8_t pos = 0;
    if (addr_bytes) frame.data[pos++] = ch->tx_id; /* ext addr byte */
    frame.data[pos++] = (uint8_t)(N_PCI_SF | len);
    memcpy(&frame.data[pos], data, len);
    pos += (uint8_t)len;

    /* Pad CAN-FD frame */
    if (frame.type != CAN_FRAME_CLASSIC) {
        while (pos < dlc_to_len(frame.dlc)) {
            frame.data[pos++] = BL_CANFD_PADDING;
        }
    }

    return hal_can_send(&frame, BL_TP_N_AS_MS);
}

static int tp_send_ff(tp_channel_t *ch, const uint8_t *data, uint32_t len)
{
    can_frame_t frame;
    uint8_t addr_bytes = ext_addr_len(ch->addr);
    uint8_t ff_overhead;

#if (CANFD_ENABLED == 1)
    /* CAN-FD FF: PCI(1) + FF_DL(4) + data, max 62 payload bytes in first frame */
    ff_overhead = addr_bytes + 5u;
    if (len > TP_MAX_FF_DL) return -1;
    frame.type = CAN_FRAME_FD_WITH_BRS;
    frame.dlc  = 15; /* 64 bytes */
#else
    /* Classic CAN FF: PCI(1) + FF_DL(2) + data, max 6 payload bytes */
    ff_overhead = addr_bytes + 3u;
    if (len > TP_MAX_FF_DL) return -1;
    frame.type = CAN_FRAME_CLASSIC;
    frame.dlc  = 8;
#endif

    frame.id       = ch->tx_id;
    frame.extended = 0;

    uint8_t pos = 0;
    if (addr_bytes) frame.data[pos++] = ch->tx_id;

#if (CANFD_ENABLED == 1)
    frame.data[pos++] = (uint8_t)(N_PCI_FF | ((len >> 24) & 0x0Fu));
    frame.data[pos++] = (uint8_t)((len >> 16) & 0xFFu);
    frame.data[pos++] = (uint8_t)((len >> 8) & 0xFFu);
    frame.data[pos++] = (uint8_t)(len & 0xFFu);
#else
    frame.data[pos++] = (uint8_t)(N_PCI_FF | ((len >> 8) & 0x0Fu));
    frame.data[pos++] = (uint8_t)(len & 0xFFu);
#endif

    uint32_t ff_data_len = (addr_bytes + (CANFD_ENABLED ? 5u : 3u) + 6u <= 8u) ? (7u - addr_bytes) : (64u - ff_overhead);
    if (ff_data_len > len) ff_data_len = len;

    memcpy(&frame.data[pos], data, ff_data_len);
    pos += (uint8_t)ff_data_len;

    /* Pad CAN-FD */
    if (frame.type != CAN_FRAME_CLASSIC) {
        uint8_t frame_len = dlc_to_len(frame.dlc);
        while (pos < frame_len) {
            frame.data[pos++] = BL_CANFD_PADDING;
        }
    }

    ch->tx_buf  = (uint8_t *)data;
    ch->tx_len  = len;
    ch->tx_pos  = ff_data_len;
    ch->tx_sn   = 1;
    ch->state   = TP_STATE_WAIT_FC;

    return hal_can_send(&frame, BL_TP_N_AS_MS);
}

static int tp_send_cf(tp_channel_t *ch)
{
    can_frame_t frame;
    uint8_t addr_bytes = ext_addr_len(ch->addr);
    uint32_t remain = ch->tx_len - ch->tx_pos;
    uint8_t max_cf_data;

#if (CANFD_ENABLED == 1)
    max_cf_data = 63u - addr_bytes;
    frame.type  = CAN_FRAME_FD_WITH_BRS;
#else
    max_cf_data = 7u - addr_bytes;
    frame.type  = CAN_FRAME_CLASSIC;
#endif

    uint32_t cf_len = (remain > max_cf_data) ? max_cf_data : remain;

    frame.id       = ch->tx_id;
    frame.extended = 0;
    frame.dlc      = len_to_dlc((uint8_t)(addr_bytes + 1u + cf_len));

    uint8_t pos = 0;
    if (addr_bytes) frame.data[pos++] = ch->tx_id;
    frame.data[pos++] = (uint8_t)(N_PCI_CF | (ch->tx_sn & 0x0Fu));
    memcpy(&frame.data[pos], &ch->tx_buf[ch->tx_pos], cf_len);
    pos += (uint8_t)cf_len;

    /* Pad CAN-FD */
    if (frame.type != CAN_FRAME_CLASSIC) {
        uint8_t frame_len = dlc_to_len(frame.dlc);
        while (pos < frame_len) {
            frame.data[pos++] = BL_CANFD_PADDING;
        }
    }

    ch->tx_sn  = (ch->tx_sn + 1) & 0x0Fu;
    ch->tx_pos += cf_len;

    if (ch->tx_pos >= ch->tx_len) {
        ch->state = TP_STATE_IDLE;
    } else {
        ch->tx_timer = hal_timer_get_ms();
        ch->state    = TP_STATE_SENDING;
    }

    return hal_can_send(&frame, BL_TP_N_AS_MS);
}

static int tp_send_fc(tp_channel_t *ch, uint8_t fs, uint8_t bs, uint8_t stmin)
{
    can_frame_t frame;
    uint8_t addr_bytes = ext_addr_len(ch->addr);

    frame.id       = ch->tx_id;
    frame.extended = 0;
    frame.type     = CAN_FRAME_CLASSIC;
    frame.dlc      = addr_bytes + 3u;

    uint8_t pos = 0;
    if (addr_bytes) frame.data[pos++] = ch->tx_id;
    frame.data[pos++] = (uint8_t)(N_PCI_FC | (fs & 0x0Fu));
    frame.data[pos++] = bs;
    frame.data[pos++] = stmin;

    (void)ch;
    return hal_can_send(&frame, BL_TP_N_AR_MS);
}

/* ── RX path ── */
static void tp_rx_process_sf(tp_channel_t *ch, const can_frame_t *frame)
{
    uint8_t addr_bytes = ext_addr_len(ch->addr);
    uint8_t sf_offset  = 1u + addr_bytes;
    uint8_t sf_dl;

#if (CANFD_ENABLED == 1)
    if (frame->type != CAN_FRAME_CLASSIC) {
        /* CAN-FD SF: SF_DL is at byte 1 (after ext addr), 0x00~0x0F = 1~64 */
        sf_dl = frame->data[sf_offset - 1u + 1u]; /* N_PCI byte */
        uint8_t len = sf_dl & 0x0Fu;
        if (len == 0) {
            /* Long SF_DL encoding: next byte has actual length */
            len = frame->data[sf_offset + 1u];
            if (len + sf_offset + 2u > 64u) return;
            memcpy(ch->rx_buf, &frame->data[sf_offset + 2u], len);
            ch->rx_len = len;
        } else {
            if (len + sf_offset > 64u) return;
            memcpy(ch->rx_buf, &frame->data[sf_offset], len);
            ch->rx_len = len;
        }
        ch->state = TP_STATE_IDLE;
        return;
    }
#endif
    /* Classic CAN SF */
    sf_dl = frame->data[addr_bytes] & 0x0Fu;
    if (sf_dl == 0 || sf_dl > (7u - addr_bytes)) return;
    memcpy(ch->rx_buf, &frame->data[sf_offset], sf_dl);
    ch->rx_len = sf_dl;
    ch->state  = TP_STATE_IDLE;
}

static void tp_rx_process_ff(tp_channel_t *ch, const can_frame_t *frame)
{
    uint8_t addr_bytes = ext_addr_len(ch->addr);
    uint32_t ff_dl;

#if (CANFD_ENABLED == 1)
    if (frame->type != CAN_FRAME_CLASSIC) {
        /* CAN-FD FF: 4-byte FF_DL */
        ff_dl  = ((uint32_t)(frame->data[addr_bytes] & 0x0Fu)) << 24;
        ff_dl |= ((uint32_t)frame->data[addr_bytes + 1u]) << 16;
        ff_dl |= ((uint32_t)frame->data[addr_bytes + 2u]) << 8;
        ff_dl |= (uint32_t)frame->data[addr_bytes + 3u];
    } else
#endif
    {
        /* Classic CAN FF: 2-byte FF_DL */
        ff_dl  = ((uint32_t)(frame->data[addr_bytes] & 0x0Fu)) << 8;
        ff_dl |= (uint32_t)frame->data[addr_bytes + 1u];
    }

    if (ff_dl > ch->rx_buf_size) {
        /* Too large — send FC OVFLW */
        tp_send_fc(ch, FC_OVFLW, 0, 0);
        ch->state = TP_STATE_IDLE;
        return;
    }

    ch->rx_len = ff_dl;
    ch->rx_pos = 0;
    ch->rx_sn  = 1;

    /* Copy FF data payload */
    uint8_t ff_data_offset;
    uint8_t ff_data_len;
#if (CANFD_ENABLED == 1)
    if (frame->type != CAN_FRAME_CLASSIC) {
        ff_data_offset = addr_bytes + 5u;
        ff_data_len    = (uint8_t)(dlc_to_len(frame->dlc) - ff_data_offset);
    } else
#endif
    {
        ff_data_offset = addr_bytes + 3u;
        ff_data_len    = (uint8_t)(8u - ff_data_offset);
    }

    if (ff_data_len > ff_dl) ff_data_len = (uint8_t)ff_dl;
    memcpy(ch->rx_buf, &frame->data[ff_data_offset], ff_data_len);
    ch->rx_pos = ff_data_len;

    /* Send FC */
    tp_send_fc(ch, FC_CTS, ch->rx_bs, ch->rx_stmin);
    ch->rx_timer = hal_timer_get_ms();
    ch->state    = TP_STATE_RECEIVING;
}

static void tp_rx_process_cf(tp_channel_t *ch, const can_frame_t *frame)
{
    uint8_t addr_bytes = ext_addr_len(ch->addr);
    uint8_t sn = frame->data[addr_bytes] & 0x0Fu;

    if (sn != (ch->rx_sn & 0x0Fu)) {
        /* Sequence number error */
        ch->state = TP_STATE_IDLE;
        return;
    }

    ch->rx_sn = (ch->rx_sn + 1) & 0x0Fu;

    uint8_t cf_data_offset = addr_bytes + 1u;
    uint8_t max_cf_data;
#if (CANFD_ENABLED == 1)
    max_cf_data = (uint8_t)(dlc_to_len(frame->dlc) - cf_data_offset);
#else
    max_cf_data = (uint8_t)(8u - cf_data_offset);
#endif

    uint32_t remain = ch->rx_len - ch->rx_pos;
    uint32_t cf_len = (remain > max_cf_data) ? max_cf_data : remain;

    memcpy(&ch->rx_buf[ch->rx_pos], &frame->data[cf_data_offset], cf_len);
    ch->rx_pos += cf_len;

    if (ch->rx_pos >= ch->rx_len) {
        /* Reception complete */
        ch->state = TP_STATE_IDLE;
    } else {
        ch->rx_timer = hal_timer_get_ms();
        /* Send next FC if block size reached */
        if (ch->rx_bs > 0) {
            static uint8_t block_count = 0;
            block_count++;
            if (block_count >= ch->rx_bs) {
                tp_send_fc(ch, FC_CTS, ch->rx_bs, ch->rx_stmin);
                block_count = 0;
            }
        }
    }
}

static void tp_rx_process_fc(tp_channel_t *ch, const can_frame_t *frame)
{
    uint8_t addr_bytes = ext_addr_len(ch->addr);
    uint8_t fs = frame->data[addr_bytes] & 0x0Fu;

    switch (fs) {
    case FC_CTS:
        ch->tx_bs    = frame->data[addr_bytes + 1u];
        ch->tx_stmin = frame->data[addr_bytes + 2u];
        ch->state    = TP_STATE_SENDING;
        ch->tx_timer = hal_timer_get_ms();
        break;
    case FC_WT:
        ch->tx_timer = hal_timer_get_ms();
        ch->state    = TP_STATE_WAIT_FC;
        break;
    case FC_OVFLW:
    default:
        ch->state = TP_STATE_IDLE;
        break;
    }
}

/* ── Public API ── */
int tp_init(tp_channel_t *ch, uint8_t *tx_buf, uint32_t tx_buf_size,
            uint8_t *rx_buf, uint32_t rx_buf_size)
{
    memset(ch, 0, sizeof(*ch));
    ch->tx_buf      = tx_buf;
    ch->tx_buf_size = tx_buf_size;
    ch->rx_buf      = rx_buf;
    ch->rx_buf_size = rx_buf_size;
    ch->state       = TP_STATE_IDLE;
    ch->addr        = TP_ADDR_NORMAL;
    ch->rx_bs       = BL_TP_BLOCKSIZE;
    ch->rx_stmin    = BL_TP_STMIN_MS;
    return 0;
}

int tp_send(tp_channel_t *ch, const uint8_t *data, uint32_t len)
{
    if (ch->state != TP_STATE_IDLE) return -1;
    if (len == 0 || len > ch->tx_buf_size) return -2;

    /* Copy to internal buffer */
    memcpy(ch->tx_buf, data, len);

    /* Try SF first */
    uint8_t addr_bytes = ext_addr_len(ch->addr);
    uint32_t sf_max = (CANFD_ENABLED ? (64u - addr_bytes - 2u) : (8u - addr_bytes - 1u));

    if (len <= sf_max) {
        return tp_send_sf(ch, data, len);
    }

    /* Multi-frame: FF */
    return tp_send_ff(ch, data, len);
}

int tp_recv(tp_channel_t *ch, uint8_t *data, uint32_t *len, uint32_t timeout_ms)
{
    (void)timeout_ms;

    if (ch->state == TP_STATE_IDLE && ch->rx_len > 0) {
        /* Data already received */
        if (data && len) {
            memcpy(data, ch->rx_buf, ch->rx_len);
            *len = ch->rx_len;
        }
        ch->rx_len = 0;
        return 0;
    }
    return -1;
}

void tp_poll(tp_channel_t *ch)
{
    can_frame_t frame;
    int rc;

    /* Check for incoming frames */
    rc = hal_can_recv(&frame, 0);
    if (rc == 0) {
        uint8_t addr_bytes = ext_addr_len(ch->addr);
        uint8_t pci = frame.data[addr_bytes] & 0xF0u;

        switch (pci) {
        case N_PCI_SF:
            tp_rx_process_sf(ch, &frame);
            break;
        case N_PCI_FF:
            tp_rx_process_ff(ch, &frame);
            break;
        case N_PCI_CF:
            if (ch->state == TP_STATE_RECEIVING) {
                tp_rx_process_cf(ch, &frame);
            }
            break;
        case N_PCI_FC:
            if (ch->state == TP_STATE_WAIT_FC) {
                tp_rx_process_fc(ch, &frame);
            }
            break;
        }
    }

    /* TX state machine */
    uint32_t now = hal_timer_get_ms();

    switch (ch->state) {
    case TP_STATE_SENDING:
        if (ch->tx_bs > 0) {
            static uint8_t tx_block_count = 0;
            tx_block_count++;
            if (tx_block_count < ch->tx_bs) {
                /* Send next CF */
                if (ch->tx_stmin == 0) {
                    tp_send_cf(ch);
                } else {
                    if ((now - ch->tx_timer) >= ch->tx_stmin) {
                        tp_send_cf(ch);
                        ch->tx_timer = now;
                    }
                }
            } else {
                /* Wait for next FC */
                ch->state    = TP_STATE_WAIT_FC;
                ch->tx_timer = now;
                tx_block_count = 0;
            }
        } else {
            /* No block size limit — send continuously */
            if (ch->tx_stmin == 0) {
                tp_send_cf(ch);
            } else {
                if ((now - ch->tx_timer) >= ch->tx_stmin) {
                    tp_send_cf(ch);
                    ch->tx_timer = now;
                }
            }
        }
        break;

    case TP_STATE_WAIT_FC:
        if ((now - ch->tx_timer) > BL_TP_N_BS_MS) {
            ch->state = TP_STATE_IDLE; /* Timeout */
        }
        break;

    case TP_STATE_RECEIVING:
        if ((now - ch->rx_timer) > BL_TP_N_CR_MS) {
            ch->state = TP_STATE_IDLE; /* Timeout */
        }
        break;

    default:
        break;
    }
}
