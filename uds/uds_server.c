#include "uds/uds_server.h"
#include "uds/iso15765.h"
#include "uds/uds_services.h"
#include "hal/hal_timer.h"
#include "config/bootloader_config.h"
#include <string.h>

static tp_channel_t uds_tp;
static uint8_t uds_tx_buf[4096];
static uint8_t uds_rx_buf[4096];

/* ── S3 server timeout ── */
static uint32_t s3_timer      = 0;
static uint8_t  s3_running    = 0;

static void s3_timer_reset(void)
{
    s3_timer   = hal_timer_get_ms();
    s3_running = 1;
}

static uint8_t s3_timer_expired(void)
{
    if (!s3_running) return 0;
    uint32_t elapsed = hal_timer_get_ms() - s3_timer;
    return (elapsed >= BL_S3SERVER_TIMEOUT_MS) ? 1u : 0u;
}

void uds_server_init(void)
{
    tp_init(&uds_tp, uds_tx_buf, sizeof(uds_tx_buf),
            uds_rx_buf, sizeof(uds_rx_buf));
    s3_running = 0;
}

void uds_server_poll(void)
{
    /* S3 timeout check — return to default session if expired */
    if (s3_timer_expired()) {
        /* Force default session on timeout */
        uint8_t req[2] = { 0x10u, 0x01u };
        uint8_t resp[8];
        uint32_t resp_len = 0;
        uds_handle_session_control(req, 2u, resp, &resp_len);
        s3_running = 0;
    }

    /* Poll ISO-TP (handles CF pacing, FC, timeouts) */
    tp_poll(&uds_tp);

    /* Try to receive a complete message */
    uint8_t req[4096];
    uint32_t req_len = sizeof(req);
    int rc = tp_recv(&uds_tp, req, &req_len, 0);
    if (rc != 0 || req_len == 0) {
        return;
    }

    /* Reset S3 on any valid request */
    s3_timer_reset();

    uint8_t resp[4096];
    uint32_t resp_len = 0;
    uint8_t sid = req[0];
    int handled = -1;

    switch (sid) {
    case 0x10: handled = uds_handle_session_control(req, req_len, resp, &resp_len); break;
    case 0x11: handled = uds_handle_ecu_reset(req, req_len, resp, &resp_len);     break;
    case 0x14: handled = uds_handle_clear_dtc(req, req_len, resp, &resp_len);     break;
    case 0x22: handled = uds_handle_read_data(req, req_len, resp, &resp_len);     break;
    case 0x27: handled = uds_handle_security_access(req, req_len, resp, &resp_len); break;
    case 0x31: handled = uds_handle_routine_control(req, req_len, resp, &resp_len); break;
    case 0x34: handled = uds_handle_request_download(req, req_len, resp, &resp_len); break;
    case 0x36: handled = uds_handle_transfer_data(req, req_len, resp, &resp_len);  break;
    case 0x37: handled = uds_handle_transfer_exit(req, req_len, resp, &resp_len);  break;
    case 0x3E: handled = uds_handle_tester_present(req, req_len, resp, &resp_len); break;
    default:
        resp[0] = 0x7Fu;
        resp[1] = sid;
        resp[2] = 0x11u;
        resp_len = 3;
        handled  = 0;
        break;
    }

    if (handled == 0 && resp_len > 0) {
        tp_send(&uds_tp, resp, resp_len);
    }
    /* handled < 0 means service returned an error — NRC already built by service */
    if (handled < 0) {
        /* Service handler already built NRC in resp via make_negative */
        /* Re-dispatch to get the NRC — this path shouldn't happen with current design */
    }
}
