/*
 * amboot (auto mcu bootloader) - ISO-TP transport tests (classic CAN and CAN FD).
 */
#include "test_common.h"
#include "pbl/protocol/isotp.h"
#include "hal/hal_comm.h"
#include "hal/hal_time.h"

static isotp_channel_t s_ch;

static int test_classic_single_frame(void)
{
    uint8_t payload[3] = { 0x22U, 0xF1U, 0x86U };
    uint8_t request[4] = { 0x03U, 0x22U, 0xF1U, 0x86U };
    uint8_t resp[16];
    uint32_t resp_len = sizeof(resp);
    hal_comm_frame_t frame;

    sim_can_reset();
    isotp_init(&s_ch, 0x7DFUL, 0x7CFUL, false, false);

    TEST_CHECK(isotp_send(&s_ch, payload, 3U, 10U) == 0);
    TEST_CHECK(sim_can_pop_tx(&frame));
    TEST_CHECK(frame.id == 0x7CFUL);
    TEST_CHECK(frame.dlc == 4U);
    TEST_CHECK(!frame.fd && !frame.extended);
    TEST_CHECK(frame.data[0] == 0x03U);
    TEST_CHECK(memcmp(&frame.data[1], payload, 3U) == 0);
    TEST_CHECK(!sim_can_pop_tx(&frame));

    sim_can_inject(0x7DFUL, request, 4U, false);
    isotp_poll(&s_ch);
    TEST_CHECK(isotp_rx_ready(&s_ch));
    TEST_CHECK(isotp_recv(&s_ch, resp, &resp_len, 0U) == 0);
    TEST_CHECK(resp_len == 3U);
    TEST_CHECK(memcmp(resp, payload, 3U) == 0);
    TEST_CHECK(!isotp_rx_ready(&s_ch));

    /* Zero-length SF is invalid and must be ignored. */
    {
        uint8_t bad[1] = { 0x00U };

        sim_can_inject(0x7DFUL, bad, 1U, false);
        isotp_poll(&s_ch);
        TEST_CHECK(!isotp_rx_ready(&s_ch));
    }

    /* Receive timeout advances simulated time. */
    {
        uint32_t t0 = hal_time_get_ms();

        resp_len = sizeof(resp);
        TEST_CHECK(isotp_recv(&s_ch, resp, &resp_len, 5U) != 0);
        TEST_CHECK((hal_time_get_ms() - t0) >= 5U);
    }

    return 0;
}

static int test_classic_multi_frame_receive(void)
{
    uint8_t message[20];
    uint8_t frame_data[8];
    uint8_t resp[32];
    uint32_t resp_len = sizeof(resp);
    hal_comm_frame_t frame;
    uint32_t i;

    for (i = 0U; i < sizeof(message); i++) {
        message[i] = (uint8_t)(0x40U + i);
    }

    sim_can_reset();
    isotp_init(&s_ch, 0x7DFUL, 0x7CFUL, false, false);

    frame_data[0] = 0x10U;
    frame_data[1] = (uint8_t)sizeof(message);
    memcpy(&frame_data[2], &message[0], 6U);
    sim_can_inject(0x7DFUL, frame_data, 8U, false);
    isotp_poll(&s_ch);
    TEST_CHECK(!isotp_rx_ready(&s_ch));
    TEST_CHECK(sim_can_pop_tx(&frame));
    TEST_CHECK(frame.id == 0x7CFUL);
    TEST_CHECK(frame.data[0] == 0x30U);
    TEST_CHECK(frame.data[1] == 0x00U);
    /* RX flow control: STmin = ISOTP_RX_STMIN_MS (5 ms). */
    TEST_CHECK(frame.data[2] == 0x05U);

    frame_data[0] = 0x21U;
    memcpy(&frame_data[1], &message[6], 7U);
    sim_can_inject(0x7DFUL, frame_data, 8U, false);
    isotp_poll(&s_ch);

    frame_data[0] = 0x22U;
    memcpy(&frame_data[1], &message[13], 7U);
    sim_can_inject(0x7DFUL, frame_data, 8U, false);
    isotp_poll(&s_ch);
    TEST_CHECK(isotp_rx_ready(&s_ch));
    TEST_CHECK(isotp_recv(&s_ch, resp, &resp_len, 0U) == 0);
    TEST_CHECK(resp_len == sizeof(message));
    TEST_CHECK(memcmp(resp, message, sizeof(message)) == 0);
    return 0;
}

static int test_classic_multi_frame_send(void)
{
    uint8_t message[20];
    uint8_t fc[3] = { 0x30U, 0x00U, 0x05U };
    hal_comm_frame_t frame;
    uint32_t start;
    uint32_t i;

    for (i = 0U; i < sizeof(message); i++) {
        message[i] = (uint8_t)(0x70U + i);
    }

    sim_can_reset();
    isotp_init(&s_ch, 0x7DFUL, 0x7CFUL, false, false);
    sim_can_inject(0x7DFUL, fc, 3U, false);
    start = hal_time_get_ms();
    TEST_CHECK(isotp_send(&s_ch, message, sizeof(message), 10U) == 0);
    TEST_CHECK(hal_time_get_ms() - start == 5U);

    TEST_CHECK(sim_can_pop_tx(&frame));
    TEST_CHECK(frame.data[0] == 0x10U && frame.data[1] == 20U);
    TEST_CHECK(frame.dlc == 8U);
    TEST_CHECK(memcmp(&frame.data[2], &message[0], 6U) == 0);

    TEST_CHECK(sim_can_pop_tx(&frame));
    TEST_CHECK(frame.data[0] == 0x21U);
    TEST_CHECK(frame.dlc == 8U);
    TEST_CHECK(memcmp(&frame.data[1], &message[6], 7U) == 0);

    TEST_CHECK(sim_can_pop_tx(&frame));
    TEST_CHECK(frame.data[0] == 0x22U);
    TEST_CHECK(frame.dlc == 8U);
    TEST_CHECK(memcmp(&frame.data[1], &message[13], 7U) == 0);
    TEST_CHECK(!sim_can_pop_tx(&frame));
    return 0;
}

static int test_block_size_and_sequence_wrap(void)
{
    uint8_t message[118];
    uint8_t fc_bs1[3] = { 0x30U, 0x01U, 0x00U };
    uint8_t fc_bs0[3] = { 0x30U, 0x00U, 0x00U };
    hal_comm_frame_t frame;
    uint32_t i;
    uint32_t frame_count = 0U;
    uint8_t expected_sn = 1U;
    uint32_t payload_offset = 6U;

    for (i = 0U; i < sizeof(message); i++) {
        message[i] = (uint8_t)(i * 3U);
    }

    sim_can_reset();
    isotp_init(&s_ch, 0x7DFUL, 0x7CFUL, false, false);
    sim_can_inject(0x7DFUL, fc_bs1, 3U, false);
    sim_can_inject(0x7DFUL, fc_bs0, 3U, false);
    TEST_CHECK(isotp_send(&s_ch, message, sizeof(message), 10U) == 0);

    TEST_CHECK(sim_can_pop_tx(&frame));
    TEST_CHECK(frame.data[0] == 0x10U);
    TEST_CHECK(frame.data[1] == 118U);
    frame_count++;

    while (sim_can_pop_tx(&frame)) {
        uint32_t payload = (sizeof(message) - payload_offset > 7U)
                           ? 7U : (sizeof(message) - payload_offset);

        TEST_CHECK((frame.data[0] & 0xF0U) == 0x20U);
        TEST_CHECK((frame.data[0] & 0x0FU) == expected_sn);
        TEST_CHECK(memcmp(&frame.data[1], &message[payload_offset],
                          payload) == 0);
        expected_sn = (uint8_t)((expected_sn + 1U) & 0x0FU);
        payload_offset += payload;
        frame_count++;
    }
    TEST_CHECK(frame_count == 17U);
    TEST_CHECK(payload_offset == sizeof(message));
    TEST_CHECK(expected_sn == 1U); /* 16 CFs: 1..15, 0 */
    return 0;
}

static int test_multi_frame_errors(void)
{
    uint8_t message[20];
    uint8_t big[4096];
    hal_comm_frame_t frame;

    memset(message, 0x11, sizeof(message));
    memset(big, 0x22, sizeof(big));
    sim_can_reset();
    isotp_init(&s_ch, 0x7DFUL, 0x7CFUL, false, false);

    TEST_CHECK(isotp_send(&s_ch, message, 0U, 10U) != 0);
    TEST_CHECK(isotp_send(&s_ch, big, sizeof(big), 10U) != 0);
    TEST_CHECK(!sim_can_pop_tx(&frame));

    /* Missing flow control eventually times out. */
    TEST_CHECK(isotp_send(&s_ch, message, sizeof(message), 10U) != 0);
    TEST_CHECK(sim_can_pop_tx(&frame));
    TEST_CHECK(frame.data[0] == 0x10U);
    TEST_CHECK(!sim_can_pop_tx(&frame));

    /* FC overflow aborts. */
    {
        uint8_t fc_overflow[3] = { 0x32U, 0x00U, 0x00U };

        sim_can_inject(0x7DFUL, fc_overflow, 3U, false);
        TEST_CHECK(isotp_send(&s_ch, message, sizeof(message), 10U) != 0);
    }
    return 0;
}

static int test_fd_single_frame(void)
{
    uint8_t payload5[5] = { 1U, 2U, 3U, 4U, 5U };
    uint8_t payload10[10] = { 1U, 2U, 3U, 4U, 5U, 6U, 7U, 8U, 9U, 10U };
    uint8_t sf_short[5] = { 0x03U, 0xAAU, 0xBBU, 0xCCU, 0x00U };
    uint8_t sf_long[12];
    uint8_t resp[32];
    uint32_t resp_len;
    hal_comm_frame_t frame;

    sim_can_reset();
    isotp_init(&s_ch, 0x7DFUL, 0x7CFUL, false, true);

    /* 1-byte SF header for <= 7 bytes on CAN FD. */
    TEST_CHECK(isotp_send(&s_ch, payload5, sizeof(payload5), 10U) == 0);
    TEST_CHECK(sim_can_pop_tx(&frame));
    TEST_CHECK(frame.fd);
    TEST_CHECK(frame.dlc == 6U);
    TEST_CHECK(frame.data[0] == 0x05U);
    TEST_CHECK(memcmp(&frame.data[1], payload5, sizeof(payload5)) == 0);
    TEST_CHECK(frame.data[6] == 0xCCU);

    /* Escape 2-byte SF header for 8..62 bytes. */
    TEST_CHECK(isotp_send(&s_ch, payload10, sizeof(payload10), 10U) == 0);
    TEST_CHECK(sim_can_pop_tx(&frame));
    TEST_CHECK(frame.fd);
    TEST_CHECK(frame.dlc == 12U);
    TEST_CHECK(frame.data[0] == 0x00U);
    TEST_CHECK(frame.data[1] == 10U);
    TEST_CHECK(memcmp(&frame.data[2], payload10, sizeof(payload10)) == 0);
    TEST_CHECK(frame.data[12] == 0xCCU);

    /* Receive 1-byte FD SF. */
    sim_can_inject_fd(0x7DFUL, sf_short, 4U, false, true);
    isotp_poll(&s_ch);
    resp_len = sizeof(resp);
    TEST_CHECK(isotp_recv(&s_ch, resp, &resp_len, 0U) == 0);
    TEST_CHECK(resp_len == 3U);
    TEST_CHECK(resp[0] == 0xAAU && resp[2] == 0xCCU);

    /* Receive escape FD SF. */
    sf_long[0] = 0x00U;
    sf_long[1] = 10U;
    memcpy(&sf_long[2], payload10, sizeof(payload10));
    sim_can_inject_fd(0x7DFUL, sf_long, 12U, false, true);
    isotp_poll(&s_ch);
    resp_len = sizeof(resp);
    TEST_CHECK(isotp_recv(&s_ch, resp, &resp_len, 0U) == 0);
    TEST_CHECK(resp_len == 10U);
    TEST_CHECK(memcmp(resp, payload10, sizeof(payload10)) == 0);
    return 0;
}

static int test_fd_multi_frame(void)
{
    uint8_t message[100];
    uint8_t frame_data[64];
    uint8_t fc[3] = { 0x30U, 0x00U, 0x00U };
    uint8_t resp[128];
    uint32_t resp_len = sizeof(resp);
    hal_comm_frame_t frame;
    uint32_t i;

    for (i = 0U; i < sizeof(message); i++) {
        message[i] = (uint8_t)(i * 5U + 1U);
    }

    /* FD multi-frame receive: FF header 5 bytes, payload 59 bytes. */
    sim_can_reset();
    isotp_init(&s_ch, 0x7DFUL, 0x7CFUL, false, true);
    frame_data[0] = 0x10U;
    test_put_be32(&frame_data[1], (uint32_t)sizeof(message));
    memcpy(&frame_data[5], &message[0], 59U);
    for (i = 64U; i < sizeof(frame_data); i++) {
        frame_data[i] = 0xCCU;
    }
    sim_can_inject_fd(0x7DFUL, frame_data, 64U, false, true);
    isotp_poll(&s_ch);
    TEST_CHECK(sim_can_pop_tx(&frame));
    TEST_CHECK(frame.fd);
    TEST_CHECK(frame.data[0] == 0x30U);

    frame_data[0] = 0x21U;
    memcpy(&frame_data[1], &message[59], sizeof(message) - 59U);
    sim_can_inject_fd(0x7DFUL, frame_data,
                      1U + (uint32_t)(sizeof(message) - 59U), false, true);
    isotp_poll(&s_ch);
    TEST_CHECK(isotp_rx_ready(&s_ch));
    TEST_CHECK(isotp_recv(&s_ch, resp, &resp_len, 0U) == 0);
    TEST_CHECK(resp_len == sizeof(message));
    TEST_CHECK(memcmp(resp, message, sizeof(message)) == 0);

    /* FD multi-frame send: FF + one CF. */
    sim_can_reset();
    sim_can_inject(0x7DFUL, fc, 3U, false);
    TEST_CHECK(isotp_send(&s_ch, message, sizeof(message), 10U) == 0);

    TEST_CHECK(sim_can_pop_tx(&frame));
    TEST_CHECK(frame.fd);
    TEST_CHECK(frame.dlc == 64U);
    TEST_CHECK(frame.data[0] == 0x10U);
    TEST_CHECK(frame.data[4] == (uint8_t)sizeof(message));
    TEST_CHECK(memcmp(&frame.data[5], &message[0], 59U) == 0);

    TEST_CHECK(sim_can_pop_tx(&frame));
    TEST_CHECK(frame.fd);
    TEST_CHECK(frame.dlc == 1U + (sizeof(message) - 59U));
    TEST_CHECK(frame.data[0] == 0x21U);
    TEST_CHECK(memcmp(&frame.data[1], &message[59],
                      sizeof(message) - 59U) == 0);
    TEST_CHECK(!sim_can_pop_tx(&frame));
    return 0;
}

int main(void)
{
    if (test_classic_single_frame() != 0) {
        return 1;
    }
    if (test_classic_multi_frame_receive() != 0) {
        return 1;
    }
    if (test_classic_multi_frame_send() != 0) {
        return 1;
    }
    if (test_block_size_and_sequence_wrap() != 0) {
        return 1;
    }
    if (test_multi_frame_errors() != 0) {
        return 1;
    }
    if (test_fd_single_frame() != 0) {
        return 1;
    }
    if (test_fd_multi_frame() != 0) {
        return 1;
    }
    (void)printf("test_isotp OK\n");
    return 0;
}
