/*
 * aboot - host-side UDS tester helpers over simulated classic CAN.
 *
 * This file is header-only and used by the PBL and SBL UDS test binaries.
 */
#ifndef ABOOT_TEST_UDS_UTIL_H
#define ABOOT_TEST_UDS_UTIL_H

#include "test_common.h"
#include "protocol/uds_server.h"
#include "hal/hal_comm.h"
#include "hal/hal_time.h"

#define UDS_TEST_REQ_ID       ABOOT_CAN_REQUEST_ID
#define UDS_TEST_RESP_ID      ABOOT_CAN_RESPONSE_ID
#define UDS_TEST_MAX_MESSAGE  1024U

typedef struct {
    uint8_t data[UDS_TEST_MAX_MESSAGE];
    uint32_t len;
} uds_test_message_t;

static void uds_test_reset(void)
{
    sim_can_reset();
    sim_can_set_auto_fc(true, 0U, 0U);
}

static void uds_test_inject_sf(const uint8_t *req, uint32_t len)
{
    uint8_t frame[8];
    uint32_t i;

    for (i = 0U; i < sizeof(frame); i++) {
        frame[i] = 0U;
    }
    frame[0] = (uint8_t)len;
    memcpy(&frame[1], req, len);
    sim_can_inject(UDS_TEST_REQ_ID, frame, 1U + len, false);
}

static int uds_test_send_request(const uint8_t *req, uint32_t len)
{
    if ((req == 0) || (len == 0U)) {
        return -1;
    }

    if (len <= 7U) {
        uds_test_inject_sf(req, len);
        uds_server_poll();
        return 0;
    }

    if (len > 4095U) {
        return -1;
    }

    /* First frame. */
    {
        uint8_t frame[8];
        uint32_t i;
        uint32_t offset = 6U;
        uint32_t total_cf = 0U;
        uint8_t sn = 1U;
        uint32_t polls;
        bool got_fc = false;

        for (i = 0U; i < sizeof(frame); i++) {
            frame[i] = 0U;
        }
        frame[0] = (uint8_t)(0x10U | ((len >> 8U) & 0x0FU));
        frame[1] = (uint8_t)(len & 0xFFU);
        memcpy(&frame[2], req, 6U);
        sim_can_inject(UDS_TEST_REQ_ID, frame, 8U, false);

        /* Poll until the ECU emits its flow control frame. */
        for (polls = 0U; polls < 100U; polls++) {
            hal_comm_frame_t tx_frame;

            uds_server_poll();
            if (sim_can_pop_tx(&tx_frame)) {
                if (((tx_frame.data[0] & 0xF0U) == 0x30U) &&
                    ((tx_frame.data[0] & 0x0FU) == 0x00U)) {
                    got_fc = true;
                    break;
                }
            }
        }
        if (!got_fc) {
            return -1;
        }

        /* Queue all consecutive frames and poll one per frame. */
        while (offset < len) {
            uint32_t chunk = len - offset;
            uint8_t cf[8];
            uint32_t j;

            if (chunk > 7U) {
                chunk = 7U;
            }
            for (j = 0U; j < sizeof(cf); j++) {
                cf[j] = 0U;
            }
            cf[0] = (uint8_t)(0x20U | (sn & 0x0FU));
            memcpy(&cf[1], &req[offset], chunk);
            sim_can_inject(UDS_TEST_REQ_ID, cf, 1U + chunk, false);
            offset += chunk;
            sn = (uint8_t)((sn + 1U) & 0x0FU);
            total_cf++;
        }

        for (polls = 0U; polls < total_cf; polls++) {
            uds_server_poll();
        }
    }

    return 0;
}

static int uds_test_read_response(uds_test_message_t *msg)
{
    hal_comm_frame_t frame;
    bool got_first = false;

    if (msg == 0) {
        return -1;
    }
    msg->len = 0U;

    while (sim_can_pop_tx(&frame)) {
        uint8_t pci;

        if ((frame.id != UDS_TEST_RESP_ID) || frame.extended) {
            continue;
        }
        pci = (uint8_t)(frame.data[0] & 0xF0U);

        if (pci == 0x30U) {
            /* Flow control frame emitted by the ECU for a request. */
            continue;
        }
        if (pci == 0x00U) {
            uint32_t len = (uint32_t)(frame.data[0] & 0x0FU);
            uint32_t i;

            if ((len == 0U) || (len > 7U) || (frame.dlc < (uint8_t)(1U + len)) ||
                (len > UDS_TEST_MAX_MESSAGE)) {
                return -1;
            }
            for (i = 0U; i < len; i++) {
                msg->data[i] = frame.data[1U + i];
            }
            msg->len = len;
            return 0;
        }
        if (pci == 0x10U) {
            uint32_t total = (((uint32_t)(frame.data[0] & 0x0FU)) << 8U) |
                             (uint32_t)frame.data[1];
            uint32_t copied = 0U;
            uint32_t i;
            uint8_t expected_sn = 1U;

            if ((total > UDS_TEST_MAX_MESSAGE) ||
                (total < 7U) || (total <= 7U) ||
                (frame.dlc < 3U)) {
                return -1;
            }
            for (i = 0U; (i < 6U) && (copied < total); i++) {
                msg->data[copied] = frame.data[2U + i];
                copied++;
            }
            got_first = true;

            while (copied < total) {
                if (!sim_can_pop_tx(&frame)) {
                    return -1;
                }
                if ((frame.id != UDS_TEST_RESP_ID) ||
                    ((frame.data[0] & 0xF0U) != 0x20U) ||
                    ((frame.data[0] & 0x0FU) != expected_sn) ||
                    (frame.dlc < 2U)) {
                    return -1;
                }
                expected_sn = (uint8_t)((expected_sn + 1U) & 0x0FU);
                for (i = 0U; (i < (uint32_t)frame.dlc - 1U) &&
                             (copied < total); i++) {
                    msg->data[copied] = frame.data[1U + i];
                    copied++;
                }
            }
            if (!got_first || (copied != total)) {
                return -1;
            }
            msg->len = total;
            return 0;
        }
        /* Ignore anything else. */
    }

    return -1;
}

static int uds_test_read_final(uds_test_message_t *msg)
{
    uint32_t attempt;

    for (attempt = 0U; attempt < 8U; attempt++) {
        if (uds_test_read_response(msg) != 0) {
            return -1;
        }
        if (!((msg->len == 3U) && (msg->data[0] == 0x7FU) &&
              (msg->data[1] != 0U) && (msg->data[2] == 0x78U))) {
            return 0;
        }
    }
    return -1;
}

static int uds_test_transact(const uint8_t *req,
                             uint32_t req_len,
                             uds_test_message_t *resp)
{
    if (uds_test_send_request(req, req_len) != 0) {
        return -1;
    }
    return uds_test_read_final(resp);
}

static int uds_test_expect_nrc(const uint8_t *req,
                               uint32_t req_len,
                               uint8_t sid,
                               uint8_t nrc)
{
    uds_test_message_t resp;

    if (uds_test_transact(req, req_len, &resp) != 0) {
        return -1;
    }
    if ((resp.len != 3U) || (resp.data[0] != 0x7FU) ||
        (resp.data[1] != sid) || (resp.data[2] != nrc)) {
        return -1;
    }
    return 0;
}

static int uds_test_unlock(void)
{
    uint8_t seed_req[2] = { 0x27U, 0x01U };
    uint8_t key_req[6] = { 0x27U, 0x02U, 0U, 0U, 0U, 0U };
    uds_test_message_t resp;
    uint32_t seed;
    uint32_t key;

    if (uds_test_transact(seed_req, sizeof(seed_req), &resp) != 0) {
        return -1;
    }
    if ((resp.len != 6U) || (resp.data[0] != 0x67U) ||
        (resp.data[1] != 0x01U)) {
        return -1;
    }
    seed = ((uint32_t)resp.data[2] << 24U) |
           ((uint32_t)resp.data[3] << 16U) |
           ((uint32_t)resp.data[4] << 8U) |
           (uint32_t)resp.data[5];
    if (seed != ABOOT_SECURITY_SEED) {
        return -1;
    }
    key = seed ^ ABOOT_SECURITY_KEY_MASK;
    test_put_be32(&key_req[2], key);

    if (uds_test_transact(key_req, sizeof(key_req), &resp) != 0) {
        return -1;
    }
    if ((resp.len != 2U) || (resp.data[0] != 0x67U) ||
        (resp.data[1] != 0x02U)) {
        return -1;
    }
    return 0;
}

#endif /* ABOOT_TEST_UDS_UTIL_H */
