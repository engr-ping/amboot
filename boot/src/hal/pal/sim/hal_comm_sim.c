/*
 * amboot (auto mcu bootloader) - simulated CAN transport.
 *
 * RX queue: frames injected by the test (tester -> ECU).
 * TX queue: frames produced by the ECU (ECU -> tester).
 */
#include "hal/hal_comm.h"
#include "amboot/ambootcfg.h"
#include "sim_board.h"

#define SIM_CAN_QUEUE_DEPTH 32U

typedef struct {
    hal_comm_frame_t frames[SIM_CAN_QUEUE_DEPTH];
    uint32_t head;
    uint32_t tail;
    uint32_t count;
} sim_can_queue_t;

static sim_can_queue_t s_rx;
static sim_can_queue_t s_tx;
static uint32_t s_comm_init_count;
static bool s_auto_fc_enabled;
static uint8_t s_auto_fc_bs;
static uint8_t s_auto_fc_stmin;

static bool queue_push(sim_can_queue_t *queue, const hal_comm_frame_t *frame)
{
    bool ok = false;

    if ((queue != 0) && (frame != 0) && (queue->count < SIM_CAN_QUEUE_DEPTH)) {
        queue->frames[queue->tail] = *frame;
        queue->tail = (queue->tail + 1U) % SIM_CAN_QUEUE_DEPTH;
        queue->count++;
        ok = true;
    }

    return ok;
}

static bool queue_pop(sim_can_queue_t *queue, hal_comm_frame_t *frame)
{
    bool ok = false;

    if ((queue != 0) && (frame != 0) && (queue->count > 0U)) {
        *frame = queue->frames[queue->head];
        queue->head = (queue->head + 1U) % SIM_CAN_QUEUE_DEPTH;
        queue->count--;
        ok = true;
    }

    return ok;
}

int hal_comm_init(void)
{
    s_comm_init_count++;
    return 0;
}

int hal_comm_send(const hal_comm_frame_t *frame, uint32_t timeout_ms)
{
    int result = -1;

    (void)timeout_ms;
    if ((frame != 0) && (frame->dlc >= 1U) &&
        ((frame->data[0] & 0xF0U) == 0x10U)) {
        if (s_auto_fc_enabled) {
            uint8_t fc[3];

            fc[0] = 0x30U;
            fc[1] = s_auto_fc_bs;
            fc[2] = s_auto_fc_stmin;
            sim_can_inject_fd(AMBOOT_CAN_REQUEST_ID, fc, 3U, frame->extended, false);
        }
    }

    if (queue_push(&s_tx, frame)) {
        result = 0;
    }
    return result;
}

int hal_comm_recv(hal_comm_frame_t *frame, uint32_t timeout_ms)
{
    (void)timeout_ms;
    return queue_pop(&s_rx, frame) ? 0 : -1;
}

void sim_can_reset(void)
{
    s_rx.head = 0U;
    s_rx.tail = 0U;
    s_rx.count = 0U;
    s_tx.head = 0U;
    s_tx.tail = 0U;
    s_tx.count = 0U;
}

void sim_can_inject_fd(uint32_t id,
                       const uint8_t *data,
                       uint32_t len,
                       bool extended,
                       bool fd)
{
    hal_comm_frame_t frame;
    uint32_t i;

    if ((data != 0) && (len <= sizeof(frame.data))) {
        frame.id = id;
        frame.extended = extended;
        frame.fd = fd;
        frame.dlc = (uint8_t)len;
        for (i = 0U; i < len; i++) {
            frame.data[i] = data[i];
        }
        for (i = len; i < sizeof(frame.data); i++) {
            frame.data[i] = 0U;
        }
        (void)queue_push(&s_rx, &frame);
    }
}

void sim_can_inject(uint32_t id,
                    const uint8_t *data,
                    uint32_t len,
                    bool extended)
{
    sim_can_inject_fd(id, data, len, extended, false);
}

bool sim_can_pop_tx(hal_comm_frame_t *frame)
{
    return queue_pop(&s_tx, frame);
}

uint32_t sim_can_tx_count(void)
{
    return s_tx.count;
}

void sim_can_set_auto_fc(bool enable, uint8_t block_size, uint8_t st_min)
{
    s_auto_fc_enabled = enable;
    s_auto_fc_bs = block_size;
    s_auto_fc_stmin = st_min;
}

uint32_t sim_get_comm_init_count(void)
{
    return s_comm_init_count;
}
