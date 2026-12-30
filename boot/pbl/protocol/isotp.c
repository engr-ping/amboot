/*
 * amboot (auto mcu bootloader) - ISO 15765-2 transport.
 *
 * Receive is a non-blocking state machine driven by isotp_poll().  Send is
 * blocking, which is acceptable in a bootloader: the ECU has nothing else to
 * do while a diagnostic response is being transmitted.
 */
#include "pbl/protocol/isotp.h"
#include "hal/hal_comm.h"
#include "hal/hal_time.h"

#define ISOTP_PCI_MASK          0xF0U
#define ISOTP_PCI_SF            0x00U
#define ISOTP_PCI_FF            0x10U
#define ISOTP_PCI_CF            0x20U
#define ISOTP_PCI_FC            0x30U

#define ISOTP_FC_CTS            0x00U
#define ISOTP_FC_WT             0x01U
#define ISOTP_FC_OVERFLOW       0x02U
/* Separation time requested from the tester for consecutive frames (ms).  Must
 * be larger than the PBL polling period (boot loop: 2 ms), otherwise a burst of
 * CFs is overwritten in the single FlexCAN RX mailbox and the block is lost. */
#define ISOTP_RX_STMIN_MS       5U

#define ISOTP_SF_MAX_CLASSIC    7U
#define ISOTP_SF_MAX_FD         62U
#define ISOTP_FF_MAX_CLASSIC    4095U
#define ISOTP_CF_MAX_CLASSIC    7U
#define ISOTP_CF_MAX_FD         63U
#define ISOTP_FD_PADDING        0xCCU
#define ISOTP_CLASSIC_PADDING   0x00U

#define ISOTP_N_CR_MS           1000U
#define ISOTP_FC_TIMEOUT_MS     1000U
#define ISOTP_CF_TIMEOUT_MS     1000U

static uint32_t isotp_sf_capacity(const isotp_channel_t *channel)
{
    return channel->fd ? ISOTP_SF_MAX_FD : ISOTP_SF_MAX_CLASSIC;
}

static void isotp_frame_init(const isotp_channel_t *channel,
                             hal_comm_frame_t *frame,
                             uint8_t dlc)
{
    uint32_t i;

    frame->id = channel->tx_id;
    frame->extended = channel->extended;
    frame->fd = channel->fd;
    frame->dlc = dlc;
    for (i = 0U; i < (uint32_t)sizeof(frame->data); i++) {
        frame->data[i] = channel->fd ? ISOTP_FD_PADDING
                                     : ISOTP_CLASSIC_PADDING;
    }
}

static int isotp_send_frame(isotp_channel_t *channel,
                            const uint8_t *data,
                            uint32_t len,
                            uint32_t timeout_ms)
{
    hal_comm_frame_t frame;
    uint32_t i;
    int result = -1;

    if ((channel == 0) || (data == 0) || (len == 0U) ||
        (len > (uint32_t)sizeof(frame.data))) {
        return -1;
    }

    isotp_frame_init(channel, &frame, (uint8_t)len);
    for (i = 0U; i < len; i++) {
        frame.data[i] = data[i];
    }

    result = hal_comm_send(&frame, timeout_ms);
    return result;
}

static int isotp_send_flow_control(isotp_channel_t *channel,
                                   uint8_t flow_status,
                                   uint8_t block_size,
                                   uint8_t st_min)
{
    uint8_t frame[3];

    frame[0] = (uint8_t)(ISOTP_PCI_FC | (flow_status & 0x0FU));
    frame[1] = block_size;
    frame[2] = st_min;
    return isotp_send_frame(channel, frame, (uint32_t)sizeof(frame),
                            ISOTP_FC_TIMEOUT_MS);
}

static bool isotp_receive_flow_control(isotp_channel_t *channel,
                                       uint8_t *block_size,
                                       uint8_t *st_min,
                                       uint32_t timeout_ms)
{
    uint32_t start;
    bool received = false;

    if ((channel == 0) || (block_size == 0) || (st_min == 0)) {
        return false;
    }

    start = hal_time_get_ms();

    while ((hal_time_get_ms() - start) < timeout_ms) {
        hal_comm_frame_t frame;

        if (hal_comm_recv(&frame, 1U) == 0) {
            if ((frame.id == channel->rx_id) &&
                (frame.extended == channel->extended) &&
                (frame.dlc >= 3U) &&
                (frame.dlc <= (uint8_t)sizeof(frame.data)) &&
                ((frame.data[0] & ISOTP_PCI_MASK) == ISOTP_PCI_FC)) {
                uint8_t status = (uint8_t)(frame.data[0] & 0x0FU);

                if (status == ISOTP_FC_CTS) {
                    *block_size = frame.data[1];
                    *st_min = frame.data[2];
                    received = true;
                    break;
                }
                if (status == ISOTP_FC_OVERFLOW) {
                    break;
                }
                /* Wait frame: continue waiting until timeout. */
            }
        }

        hal_time_delay_ms(1U);
    }

    return received;
}

void isotp_init(isotp_channel_t *channel,
                uint32_t rx_id,
                uint32_t tx_id,
                bool extended,
                bool fd)
{
    if (channel != 0) {
        channel->rx_id = rx_id;
        channel->tx_id = tx_id;
        channel->extended = extended;
        channel->fd = fd;
        isotp_reset(channel);
    }
}

void isotp_reset(isotp_channel_t *channel)
{
    if (channel != 0) {
        channel->rx_len = 0U;
        channel->rx_pos = 0U;
        channel->rx_sn = 0U;
        channel->rx_state = (uint8_t)ISOTP_RX_IDLE;
        channel->rx_last_ms = hal_time_get_ms();
    }
}

static void isotp_handle_first_frame(isotp_channel_t *channel,
                                     const hal_comm_frame_t *frame)
{
    uint32_t len;
    uint32_t header;
    uint32_t payload;
    uint32_t i;

    header = channel->fd ? 5U : 2U;

    if ((frame->dlc <= header) ||
        ((uint32_t)frame->dlc > (uint32_t)sizeof(frame->data))) {
        (void)isotp_send_flow_control(channel, ISOTP_FC_OVERFLOW, 0U, 0U);
        isotp_reset(channel);
        return;
    }

    if (channel->fd) {
        len = ((uint32_t)frame->data[1] << 24U) |
              ((uint32_t)frame->data[2] << 16U) |
              ((uint32_t)frame->data[3] << 8U) |
              (uint32_t)frame->data[4];
    } else {
        len = ((uint32_t)(frame->data[0] & 0x0FU) << 8U) |
              (uint32_t)frame->data[1];
    }

    if ((len == 0U) || (len > (uint32_t)sizeof(channel->rx_buf))) {
        (void)isotp_send_flow_control(channel, ISOTP_FC_OVERFLOW, 0U, 0U);
        isotp_reset(channel);
        return;
    }

    payload = (uint32_t)frame->dlc - header;
    if (payload > len) {
        payload = len;
    }

    for (i = 0U; i < payload; i++) {
        channel->rx_buf[i] = frame->data[header + i];
    }

    channel->rx_len = len;
    channel->rx_pos = payload;
    channel->rx_sn = 0U;
    channel->rx_state = (uint8_t)ISOTP_RX_IN_PROGRESS;
    channel->rx_last_ms = hal_time_get_ms();

    if (channel->rx_pos >= channel->rx_len) {
        channel->rx_state = (uint8_t)ISOTP_RX_COMPLETE;
    } else {
        (void)isotp_send_flow_control(channel, ISOTP_FC_CTS, 0U, ISOTP_RX_STMIN_MS);
    }
}

static void isotp_handle_consecutive_frame(isotp_channel_t *channel,
                                           const hal_comm_frame_t *frame)
{
    uint8_t sn;
    uint8_t expected;
    uint32_t payload;
    uint32_t remaining;
    uint32_t i;

    if (channel->rx_state != (uint8_t)ISOTP_RX_IN_PROGRESS) {
        return;
    }

    if ((frame->dlc == 0U) ||
        ((uint32_t)frame->dlc > (uint32_t)sizeof(frame->data))) {
        return;
    }

    if (channel->rx_pos > channel->rx_len) {
        isotp_reset(channel);
        return;
    }

    if (channel->rx_pos == channel->rx_len) {
        channel->rx_state = (uint8_t)ISOTP_RX_COMPLETE;
        channel->rx_last_ms = hal_time_get_ms();
        return;
    }

    sn = (uint8_t)(frame->data[0] & 0x0FU);
    expected = (uint8_t)((channel->rx_sn + 1U) & 0x0FU);
    if (sn != expected) {
        isotp_reset(channel);
        return;
    }

    remaining = channel->rx_len - channel->rx_pos;
    payload = (uint32_t)frame->dlc - 1U;
    if (payload > remaining) {
        payload = remaining;
    }

    for (i = 0U; i < payload; i++) {
        channel->rx_buf[channel->rx_pos + i] = frame->data[1U + i];
    }

    channel->rx_pos += payload;
    channel->rx_sn = sn;
    channel->rx_last_ms = hal_time_get_ms();

    if (channel->rx_pos >= channel->rx_len) {
        channel->rx_state = (uint8_t)ISOTP_RX_COMPLETE;
    }
}

void isotp_poll(isotp_channel_t *channel)
{
    hal_comm_frame_t frame;

    if (channel == 0) {
        return;
    }

    if (hal_comm_recv(&frame, 0U) == 0) {
        if ((frame.id == channel->rx_id) &&
            (frame.extended == channel->extended) &&
            (frame.dlc >= 1U) &&
            ((uint32_t)frame.dlc <= (uint32_t)sizeof(frame.data))) {
            switch (frame.data[0] & ISOTP_PCI_MASK) {
            case ISOTP_PCI_SF: {
                uint32_t len = 0U;
                uint32_t offset;
                uint32_t i;
                uint8_t low;
                bool valid = false;

                low = (uint8_t)(frame.data[0] & 0x0FU);
                if (channel->fd) {
                    if (low == 0U) {
                        offset = 2U;
                        if (frame.dlc >= 2U) {
                            len = (uint32_t)frame.data[1];
                            valid = (len >= 8U) &&
                                    (len <= ISOTP_SF_MAX_FD);
                        }
                    } else {
                        offset = 1U;
                        len = (uint32_t)low;
                        valid = (len >= 1U) &&
                                (len <= ISOTP_SF_MAX_CLASSIC);
                    }
                } else {
                    offset = 1U;
                    len = (uint32_t)low;
                    valid = (len >= 1U) &&
                            (len <= ISOTP_SF_MAX_CLASSIC);
                }

                if (valid &&
                    (len <= (uint32_t)sizeof(channel->rx_buf)) &&
                    ((uint32_t)frame.dlc >= (offset + len))) {
                    for (i = 0U; i < len; i++) {
                        channel->rx_buf[i] = frame.data[offset + i];
                    }
                    channel->rx_len = len;
                    channel->rx_pos = len;
                    channel->rx_sn = 0U;
                    channel->rx_state = (uint8_t)ISOTP_RX_COMPLETE;
                    channel->rx_last_ms = hal_time_get_ms();
                }
                break;
            }
            case ISOTP_PCI_FF:
                isotp_handle_first_frame(channel, &frame);
                break;
            case ISOTP_PCI_CF:
                isotp_handle_consecutive_frame(channel, &frame);
                break;
            default:
                /* Flow control frames are consumed by isotp_send(). */
                break;
            }
        }
    }

    if ((channel->rx_state == (uint8_t)ISOTP_RX_IN_PROGRESS) &&
        ((hal_time_get_ms() - channel->rx_last_ms) > ISOTP_N_CR_MS)) {
        isotp_reset(channel);
    }
}

bool isotp_rx_ready(const isotp_channel_t *channel)
{
    return ((channel != 0) &&
            (channel->rx_state == (uint8_t)ISOTP_RX_COMPLETE));
}

int isotp_recv(isotp_channel_t *channel,
               uint8_t *data,
               uint32_t *len,
               uint32_t timeout_ms)
{
    uint32_t start;
    int result = -1;

    if ((channel == 0) || (data == 0) || (len == 0)) {
        return -1;
    }

    start = hal_time_get_ms();

    for (;;) {
        isotp_poll(channel);

        if (channel->rx_state == (uint8_t)ISOTP_RX_COMPLETE) {
            uint32_t copy_len = channel->rx_len;
            uint32_t i;

            if (copy_len > (uint32_t)sizeof(channel->rx_buf)) {
                copy_len = (uint32_t)sizeof(channel->rx_buf);
            }
            if (copy_len > *len) {
                copy_len = *len;
            }
            for (i = 0U; i < copy_len; i++) {
                data[i] = channel->rx_buf[i];
            }
            *len = copy_len;
            isotp_reset(channel);
            result = 0;
            break;
        }

        if ((timeout_ms == 0U) ||
            ((hal_time_get_ms() - start) >= timeout_ms)) {
            break;
        }

        hal_time_delay_ms(1U);
    }

    return result;
}

int isotp_send(isotp_channel_t *channel,
               const uint8_t *data,
               uint32_t len,
               uint32_t timeout_ms)
{
    hal_comm_frame_t frame;
    uint32_t offset;
    uint32_t header;
    uint32_t dlc;
    uint32_t chunk;
    uint32_t sf_capacity;
    uint32_t i;
    uint8_t sn;
    uint8_t block_size = 0U;
    uint8_t st_min = 0U;
    uint32_t block_count = 0U;
    int result = -1;

    if ((channel == 0) || (data == 0) || (len == 0U)) {
        return -1;
    }

    if ((!channel->fd) && (len > ISOTP_FF_MAX_CLASSIC)) {
        return -1;
    }

    sf_capacity = isotp_sf_capacity(channel);

    if (len <= sf_capacity) {
        uint8_t buffer[64];
        uint32_t sf_header;

        if (channel->fd && (len > ISOTP_SF_MAX_CLASSIC)) {
            buffer[0] = ISOTP_PCI_SF;
            buffer[1] = (uint8_t)len;
            sf_header = 2U;
        } else {
            buffer[0] = (uint8_t)(ISOTP_PCI_SF | (len & 0x0FU));
            sf_header = 1U;
        }

        for (i = 0U; i < len; i++) {
            buffer[sf_header + i] = data[i];
        }

        result = isotp_send_frame(channel, buffer, sf_header + len,
                                  timeout_ms);
        return result;
    }

    /* First frame. */
    header = channel->fd ? 5U : 2U;
    dlc = channel->fd ? 64U : 8U;
    chunk = dlc - header;
    if (chunk > len) {
        chunk = len;
    }

    isotp_frame_init(channel, &frame, (uint8_t)dlc);

    if (channel->fd) {
        frame.data[0] = ISOTP_PCI_FF;
        frame.data[1] = (uint8_t)(len >> 24U);
        frame.data[2] = (uint8_t)(len >> 16U);
        frame.data[3] = (uint8_t)(len >> 8U);
        frame.data[4] = (uint8_t)len;
    } else {
        frame.data[0] = (uint8_t)(ISOTP_PCI_FF |
                                  ((len >> 8U) & 0x0FU));
        frame.data[1] = (uint8_t)(len & 0xFFU);
    }

    for (i = 0U; i < chunk; i++) {
        frame.data[header + i] = data[i];
    }

    if (hal_comm_send(&frame, timeout_ms) != 0) {
        return -1;
    }

    if (!isotp_receive_flow_control(channel, &block_size, &st_min,
                                    ISOTP_FC_TIMEOUT_MS)) {
        return -1;
    }

    offset = chunk;
    sn = 1U;
    block_count = 0U;

    while (offset < len) {
        uint32_t max_payload = channel->fd ? ISOTP_CF_MAX_FD
                                           : ISOTP_CF_MAX_CLASSIC;
        uint32_t payload = len - offset;

        if (payload > max_payload) {
            payload = max_payload;
        }

        isotp_frame_init(channel, &frame, (uint8_t)(payload + 1U));
        frame.data[0] = (uint8_t)(ISOTP_PCI_CF | (sn & 0x0FU));
        for (i = 0U; i < payload; i++) {
            frame.data[1U + i] = data[offset + i];
        }

        if (hal_comm_send(&frame, timeout_ms) != 0) {
            return -1;
        }

        offset += payload;
        sn = (uint8_t)((sn + 1U) & 0x0FU);
        block_count++;

        if ((offset < len) && (block_size != 0U) &&
            (block_count >= (uint32_t)block_size)) {
            if (!isotp_receive_flow_control(channel, &block_size, &st_min,
                                            ISOTP_FC_TIMEOUT_MS)) {
                return -1;
            }
            block_count = 0U;
        }

        if ((offset < len) && (st_min != 0U)) {
            /* Round sub-millisecond STmin up; reserved values use 127 ms. */
            uint32_t delay = (st_min <= 0x7FU) ? st_min :
                             ((st_min >= 0xF1U) && (st_min <= 0xF9U) ? 1U : 127U);
            hal_time_delay_ms(delay);
        }
    }

    result = 0;
    return result;
}
