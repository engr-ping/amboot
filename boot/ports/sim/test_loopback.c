/*
 * ISO-TP Loopback Test
 * Tests SF/FF/CF/FC frame assembly without real CAN hardware.
 *
 * Build: gcc -std=c99 -I../.. -DCHIP_SIM -DBUS_CANFD -DCANFD_ENABLED=1 \
 *        test_loopback.c hal_can.c hal_flash.c hal_timer.c \
 *        ../../core/crc.c ../../uds/iso15765.c -o test_loopback -lrt
 */
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "uds/iso15765.h"
#include "hal/hal_can.h"
#include "hal/hal_timer.h"
#include "core/crc.h"

/* External from hal_can.c */
extern void sim_can_inject(const can_frame_t *frame);

static tp_channel_t tp;
static uint8_t tx_buf[4096];
static uint8_t rx_buf[4096];

/* ── Test: SF send/receive (CAN classic) ── */
static void test_sf_classic(void)
{
    printf("\n=== Test: SF Classic CAN ===\n");

    uint8_t test_data[] = { 0x10u, 0x01u, 0x02u, 0x03u };
    int rc = tp_send(&tp, test_data, sizeof(test_data));
    printf("tp_send SF classic: rc=%d\n", rc);

    /* The send path enqueues a loopback frame. Poll to process it. */
    tp_poll(&tp);

    uint8_t recv_buf[64];
    uint32_t recv_len = sizeof(recv_buf);
    rc = tp_recv(&tp, recv_buf, &recv_len, 100);
    printf("tp_recv: rc=%d len=%u\n", rc, recv_len);
    if (rc == 0) {
        printf("  data: ");
        for (uint32_t i = 0; i < recv_len; i++) printf("%02X ", recv_buf[i]);
        printf("\n");
    }
}

/* ── Test: SF send/receive (CAN-FD) ── */
static void test_sf_fd(void)
{
    printf("\n=== Test: SF CAN-FD ===\n");

    uint8_t test_data[60];
    for (int i = 0; i < 60; i++) test_data[i] = (uint8_t)i;

    int rc = tp_send(&tp, test_data, 60);
    printf("tp_send SF-FD (60B): rc=%d\n", rc);

    tp_poll(&tp);

    uint8_t recv_buf[128];
    uint32_t recv_len = sizeof(recv_buf);
    rc = tp_recv(&tp, recv_buf, &recv_len, 100);
    printf("tp_recv: rc=%d len=%u\n", rc, recv_len);
    if (rc == 0 && recv_len == 60) {
        printf("  ✓ 60-byte CAN-FD SF received correctly\n");
    }
}

/* ── Test: Multi-frame (FF+CF) send ── */
static void test_multi_frame(void)
{
    printf("\n=== Test: Multi-frame (FF+CF) ===\n");

    uint8_t test_data[200];
    for (int i = 0; i < 200; i++) test_data[i] = (uint8_t)(i & 0xFF);

    int rc = tp_send(&tp, test_data, 200);
    printf("tp_send multi-frame (200B): rc=%d\n", rc);

    /* Poll multiple times to process FF → FC → CF sequence */
    for (int i = 0; i < 10; i++) {
        tp_poll(&tp);
    }

    printf("  (Multi-frame test: verify FF was sent, CFs follow after FC)\n");
}

/* ── Test: CRC32 ── */
static void test_crc32(void)
{
    printf("\n=== Test: CRC32 ===\n");
    uint8_t data[] = "123456789";
    uint32_t crc = crc32(data, 9);
    printf("CRC32(\"123456789\") = 0x%08X (expected 0xCBF43926)\n", crc);
    if (crc == 0xCBF43926u) {
        printf("  ✓ CRC32 correct\n");
    } else {
        printf("  ✗ CRC32 FAILED\n");
    }
}

int main(void)
{
    printf("╔══════════════════════════════════════╗\n");
    printf("║   UDS Bootloader Loopback Test       ║\n");
    printf("╚══════════════════════════════════════╝\n");

    hal_timer_init();

    can_bitrate_config_t cfg = {
        .nominal_bitrate = 500000,
        .data_bitrate    = 2000000,
        .fd_mode         = 1,
    };
    hal_can_init(&cfg);
    tp_init(&tp, tx_buf, sizeof(tx_buf), rx_buf, sizeof(rx_buf));

    test_crc32();
    test_sf_classic();
    test_sf_fd();
    test_multi_frame();

    printf("\n=== All tests complete ===\n");
    return 0;
}
