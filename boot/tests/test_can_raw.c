/*
 * amboot (auto mcu bootloader) - identifier + payload-buffer CAN interface tests (hal_comm_send_raw /
 * hal_comm_recv_raw). Runs on the host simulation PAL.
 */
#include "test_common.h"
#include "hal/hal_comm.h"

static int test_send_raw_standard(void)
{
    static const uint8_t payload[5] = { 0x02U, 0x10U, 0x03U, 0xAAU, 0x55U };
    hal_comm_frame_t frame;

    sim_can_reset();
    TEST_CHECK(hal_comm_send_raw(0x7CFUL, false, payload, 5U, 10U) == 0);
    TEST_CHECK(sim_can_pop_tx(&frame));
    TEST_CHECK(frame.id == 0x7CFUL);
    TEST_CHECK(frame.dlc == 5U);
    TEST_CHECK(!frame.extended && !frame.fd);
    TEST_CHECK(memcmp(frame.data, payload, 5U) == 0);
    TEST_CHECK(!sim_can_pop_tx(&frame));

    /* Zero-length frame: DLC 0, no buffer needed. */
    TEST_CHECK(hal_comm_send_raw(0x123UL, false, 0, 0U, 10U) == 0);
    TEST_CHECK(sim_can_pop_tx(&frame));
    TEST_CHECK(frame.id == 0x123UL && frame.dlc == 0U);
    return 0;
}

static int test_send_raw_extended(void)
{
    static const uint8_t payload[8] = { 1U, 2U, 3U, 4U, 5U, 6U, 7U, 8U };
    hal_comm_frame_t frame;

    sim_can_reset();
    TEST_CHECK(hal_comm_send_raw(0x18DAF110UL, true, payload, 8U, 10U) == 0);
    TEST_CHECK(sim_can_pop_tx(&frame));
    TEST_CHECK(frame.id == 0x18DAF110UL);
    TEST_CHECK(frame.extended && frame.dlc == 8U);
    TEST_CHECK(memcmp(frame.data, payload, 8U) == 0);
    return 0;
}

static int test_send_raw_rejects_invalid(void)
{
    static const uint8_t payload[9] = { 0 };

    sim_can_reset();
    /* len > 8 for classic CAN. */
    TEST_CHECK(hal_comm_send_raw(0x100UL, false, payload, 9U, 10U) != 0);
    /* NULL buffer with a non-zero length. */
    TEST_CHECK(hal_comm_send_raw(0x100UL, false, 0, 3U, 10U) != 0);
    /* 11-bit identifier out of range. */
    TEST_CHECK(hal_comm_send_raw(0x800UL, false, payload, 1U, 10U) != 0);
    /* 29-bit identifier out of range. */
    TEST_CHECK(hal_comm_send_raw(0x20000000UL, true, payload, 1U, 10U) != 0);
    /* Nothing reached the bus. */
    TEST_CHECK(sim_can_tx_count() == 0U);
    return 0;
}

static int test_recv_raw(void)
{
    static const uint8_t request[4] = { 0x03U, 0x22U, 0xF1U, 0x86U };
    uint32_t id = 0U;
    bool extended = true;
    uint8_t data[8];
    uint8_t len = 0U;

    sim_can_reset();
    /* Empty bus: non-blocking receive returns -1 and leaves outputs alone. */
    TEST_CHECK(hal_comm_recv_raw(&id, &extended, data, &len, 0U) != 0);

    sim_can_inject(0x7DFUL, request, 4U, false);
    TEST_CHECK(hal_comm_recv_raw(&id, &extended, data, &len, 0U) == 0);
    TEST_CHECK(id == 0x7DFUL);
    TEST_CHECK(!extended);
    TEST_CHECK(len == 4U);
    TEST_CHECK(memcmp(data, request, 4U) == 0);

    /* Invalid output pointers are rejected. */
    TEST_CHECK(hal_comm_recv_raw(0, &extended, data, &len, 0U) != 0);
    TEST_CHECK(hal_comm_recv_raw(&id, &extended, 0, &len, 0U) != 0);
    return 0;
}

static int test_send_then_receive_loopback(void)
{
    static const uint8_t payload[3] = { 0x22U, 0xF1U, 0x86U };
    uint32_t id = 0U;
    bool extended = false;
    uint8_t data[8];
    uint8_t len = 0U;
    hal_comm_frame_t frame;

    sim_can_reset();
    TEST_CHECK(hal_comm_send_raw(0x7CFUL, false, payload, 3U, 10U) == 0);
    /* The simulated TX queue is separate from the RX queue: move the frame
     * to RX the way the bus would, then read it back with the raw API. */
    TEST_CHECK(sim_can_pop_tx(&frame));
    sim_can_inject(frame.id, frame.data, frame.dlc, frame.extended);
    TEST_CHECK(hal_comm_recv_raw(&id, &extended, data, &len, 0U) == 0);
    TEST_CHECK(id == 0x7CFUL && len == 3U);
    TEST_CHECK(memcmp(data, payload, 3U) == 0);
    return 0;
}

int main(void)
{
    if (test_send_raw_standard() != 0) {
        return 1;
    }
    if (test_send_raw_extended() != 0) {
        return 1;
    }
    if (test_send_raw_rejects_invalid() != 0) {
        return 1;
    }
    if (test_recv_raw() != 0) {
        return 1;
    }
    if (test_send_then_receive_loopback() != 0) {
        return 1;
    }
    (void)printf("test_can_raw OK\n");
    return 0;
}
