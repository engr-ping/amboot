/*
 * aboot - SBL UDS flash download, erase and finalize tests (ABOOT_TARGET_SBL).
 */
#include "test_common.h"
#include <setjmp.h>
#include "aboot/boot_manager.h"
#include "aboot/crc32.h"
#include "aboot/flash_engine.h"
#include "protocol/flash_service.h"
#include "test_uds_util.h"
#include "hal/hal_flash.h"

static jmp_buf s_jmp;
static uint32_t s_hook_pc;
static bool s_hook_reset;

static void control_hook(uint32_t pc, bool reset)
{
    s_hook_pc = pc;
    s_hook_reset = reset;
    (void)longjmp(s_jmp, 1);
}

static void setup_sbl(void)
{
    sim_reset_all();
    sim_flash_reset();
    (void)hal_flash_init();
    boot_mgr_init();
    uds_server_init();
    uds_test_reset();
    sim_set_control_hook(control_hook);
}

static uint32_t build_request_download(uint32_t addr, uint32_t size,
                                       uint8_t *req)
{
    req[0] = 0x34U;
    req[1] = 0x00U;
    req[2] = 0x44U;
    test_put_be32(&req[3], addr);
    test_put_be32(&req[7], size);
    return 11U;
}

static uint32_t build_transfer(uint8_t bsc, const uint8_t *data,
                               uint32_t data_len, uint8_t *req)
{
    req[0] = 0x36U;
    req[1] = bsc;
    if (data_len > 0U) {
        memcpy(&req[2], data, data_len);
    }
    return 2U + data_len;
}

static uint32_t build_exit(uint32_t crc, uint8_t *req)
{
    req[0] = 0x37U;
    test_put_be32(&req[1], crc);
    return 5U;
}

static uint32_t build_routine(uint8_t sub, uint16_t rid,
                              const uint8_t *params, uint32_t params_len,
                              uint8_t *req)
{
    req[0] = 0x31U;
    req[1] = sub;
    req[2] = (uint8_t)(rid >> 8U);
    req[3] = (uint8_t)(rid & 0xFFU);
    if (params_len > 0U) {
        memcpy(&req[4], params, params_len);
    }
    return 4U + params_len;
}

static void fill_flash(uint32_t addr, uint32_t len, uint8_t value)
{
    uint8_t chunk[64];
    uint32_t i;
    uint32_t offset = 0U;

    for (i = 0U; i < sizeof(chunk); i++) {
        chunk[i] = value;
    }
    while (offset < len) {
        uint32_t n = len - offset;

        if (n > sizeof(chunk)) {
            n = sizeof(chunk);
        }
        sim_flash_set(addr + offset, chunk, n);
        offset += n;
    }
}

static bool flash_all_value(uint32_t addr, uint32_t len, uint8_t value)
{
    const uint8_t *ptr = sim_flash_ptr(addr);
    uint32_t i;

    if (ptr == 0) {
        return false;
    }
    for (i = 0U; i < len; i++) {
        if (ptr[i] != value) {
            return false;
        }
    }
    return true;
}

static int test_sbl_download_finalize_reset(void)
{
    uint8_t image[29];
    uint8_t req[64];
    uint8_t out[32];
    uds_test_message_t resp;
    uint32_t crc;
    uint32_t req_len;
    uint32_t i;
    uint32_t bsc;
    uint32_t offset;
    static const uint8_t chunks[] = { 3U, 5U, 5U, 5U, 5U, 5U, 1U };
    uint32_t reset_before;

    setup_sbl();
    for (i = 0U; i < sizeof(image); i++) {
        image[i] = (uint8_t)(0x60U + i);
    }
    test_put_le32(&image[0], 0x20008000UL);
    test_put_le32(&image[4], ABOOT_APP0_BASE + 0x101UL);
    crc = crc32_compute(image, sizeof(image));

    /* Pre-existing valid APP0 and failure state. */
    test_install_app(0U);
    TEST_CHECK(test_app_signature_valid(0U));
    TEST_CHECK(boot_mgr_set_active_app(0U));
    TEST_CHECK(boot_mgr_set_attempt_count(2U));
    TEST_CHECK(boot_mgr_set_upgrade_request(ABOOT_BOOT_REQ_UPGRADE));

    /* Re-entering the same programming session keeps SBL unlocked. */
    req[0] = 0x10U;
    req[1] = 0x02U;
    TEST_CHECK(uds_test_transact(req, 2U, &resp) == 0);
    TEST_CHECK(resp.data[0] == 0x50U);
    req_len = build_routine(0x01U, 0xFF01U, 0, 0U, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x31U, 0x24U) == 0);

    /* RequestDownload: pending 0x78 first, then 0x74; slot is erased. */
    req_len = build_request_download(ABOOT_APP0_BASE, sizeof(image), req);
    TEST_CHECK(uds_test_send_request(req, req_len) == 0);
    TEST_CHECK(uds_test_read_response(&resp) == 0);
    TEST_CHECK(resp.len == 3U && resp.data[0] == 0x7FU &&
               resp.data[1] == 0x34U && resp.data[2] == 0x78U);
    TEST_CHECK(uds_test_read_response(&resp) == 0);
    TEST_CHECK(resp.len == 4U && resp.data[0] == 0x74U &&
               resp.data[1] == 0x20U && resp.data[2] == 0x04U &&
               resp.data[3] == 0x02U);
    TEST_CHECK(!test_app_signature_valid(0U));
    TEST_CHECK(flash_all_value(ABOOT_APP0_BASE, ABOOT_FLASH_SECTOR_SIZE,
                               0xFFU));

    /* Wrong BSC is rejected, then staged phrases across block boundaries. */
    req_len = build_transfer(2U, &image[0], 1U, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x36U, 0x73U) == 0);

    offset = 0U;
    bsc = 1U;
    for (i = 0U; i < sizeof(chunks); i++) {
        uint32_t chunk = chunks[i];

        req_len = build_transfer((uint8_t)bsc, &image[offset], chunk, req);
        TEST_CHECK(uds_test_transact(req, req_len, &resp) == 0);
        TEST_CHECK(resp.len == 2U && resp.data[0] == 0x76U &&
                   resp.data[1] == (uint8_t)bsc);
        offset += chunk;
        bsc++;
    }
    TEST_CHECK(offset == sizeof(image));

    /* TransferExit must have all bytes; bad CRC does not flush/complete. */
    req_len = build_routine(0x01U, 0xFF01U, 0, 0U, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x31U, 0x24U) == 0);
    req_len = build_exit(crc ^ 1UL, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x37U, 0x72U) == 0);
    req_len = build_exit(crc, req);
    TEST_CHECK(uds_test_transact(req, req_len, &resp) == 0);
    TEST_CHECK(resp.len == 1U && resp.data[0] == 0x77U);

    /* Flushed final partial phrase is padded with 0xFF. */
    TEST_CHECK(hal_flash_read(ABOOT_APP0_BASE, out, sizeof(out)) == 0);
    TEST_CHECK(memcmp(out, image, sizeof(image)) == 0);
    for (i = sizeof(image); i < sizeof(out); i++) {
        TEST_CHECK(out[i] == 0xFFU);
    }
    TEST_CHECK(!test_app_signature_valid(0U));

    /* Finalize with wrong CRC parameter is rejected. */
    {
        uint8_t crc_bytes[4];

        test_put_be32(crc_bytes, crc ^ 1UL);
        req_len = build_routine(0x01U, 0xFF01U, crc_bytes, 4U, req);
        TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x31U, 0x72U) == 0);
        TEST_CHECK(!test_app_signature_valid(0U));
        TEST_CHECK(boot_mgr_get_upgrade_request(&bsc));
        TEST_CHECK(bsc == ABOOT_BOOT_REQ_UPGRADE);
    }

    /* Finalize verifies flash CRC, writes magic phrase, clears state. */
    {
        uint8_t crc_bytes[4];
        uint8_t phrase[8];

        test_put_be32(crc_bytes, crc);
        req_len = build_routine(0x01U, 0xFF01U, crc_bytes, 4U, req);
        TEST_CHECK(uds_test_transact(req, req_len, &resp) == 0);
        TEST_CHECK(resp.len == 5U && resp.data[0] == 0x71U &&
                   resp.data[1] == 0x01U && resp.data[2] == 0xFFU &&
                   resp.data[3] == 0x01U && resp.data[4] == 0x00U);

        TEST_CHECK(hal_flash_read(ABOOT_APP0_BASE + ABOOT_APP0_SIZE - 8UL,
                                  phrase, sizeof(phrase)) == 0);
        TEST_CHECK(test_get_le32(&phrase[0]) == 0xFFFFFFFFUL);
        TEST_CHECK(test_get_le32(&phrase[4]) == ABOOT_APP_VALID_MAGIC);
        TEST_CHECK(test_app_signature_valid(0U));
        TEST_CHECK(test_app_vector_valid(0U));
        TEST_CHECK(boot_mgr_get_upgrade_request(&bsc));
        TEST_CHECK(bsc == ABOOT_BOOT_REQ_NONE);
        TEST_CHECK(boot_mgr_get_attempt_count(&bsc));
        TEST_CHECK(bsc == 0U);
        TEST_CHECK(!flash_service_download_active());
    }

    /* Deferred ECU reset after positive response. */
    req[0] = 0x11U;
    req[1] = 0x01U;
    reset_before = sim_get_reset_count();
    s_hook_pc = 0U;
    s_hook_reset = false;
    if (setjmp(s_jmp) == 0) {
        uds_test_inject_sf(req, 2U);
        uds_server_poll();
        TEST_CHECK(0);
    }
    TEST_CHECK(s_hook_reset);
    TEST_CHECK(sim_get_reset_count() == reset_before + 1U);
    TEST_CHECK(uds_test_read_response(&resp) == 0);
    TEST_CHECK(resp.len == 2U && resp.data[0] == 0x51U &&
               resp.data[1] == 0x01U);
    return 0;
}

static int test_sbl_erase_and_errors(void)
{
    uint8_t req[64];
    uint8_t params[4];
    uds_test_message_t resp;
    uint32_t req_len;

    setup_sbl();

    /* Erase all enabled application slots: pending then positive. */
    fill_flash(ABOOT_FLASH_BASE, ABOOT_FLASH_SIZE, 0xA5U);
    req_len = build_routine(0x01U, 0xFF00U, 0, 0U, req);
    TEST_CHECK(uds_test_send_request(req, req_len) == 0);
    TEST_CHECK(uds_test_read_response(&resp) == 0);
    TEST_CHECK(resp.len == 3U && resp.data[0] == 0x7FU &&
               resp.data[1] == 0x31U && resp.data[2] == 0x78U);
    TEST_CHECK(uds_test_read_response(&resp) == 0);
    TEST_CHECK(resp.len == 5U && resp.data[0] == 0x71U &&
               resp.data[1] == 0x01U && resp.data[2] == 0xFFU &&
               resp.data[3] == 0x00U && resp.data[4] == 0x00U);
    TEST_CHECK(flash_all_value(ABOOT_PBL_BASE, ABOOT_PBL_SIZE, 0xA5U));
    TEST_CHECK(flash_all_value(ABOOT_APP0_BASE, ABOOT_APP0_SIZE, 0xFFU));
    TEST_CHECK(flash_all_value(ABOOT_APP1_BASE, ABOOT_APP1_SIZE, 0xFFU));
    TEST_CHECK(flash_all_value(ABOOT_APP2_BASE, ABOOT_APP2_SIZE, 0xFFU));
    TEST_CHECK(flash_all_value(ABOOT_PERSIST_ADDR, ABOOT_PERSIST_SIZE,
                               0xA5U));

    /* 0xFF02 with optional slot index erases only that slot. */
    fill_flash(ABOOT_APP0_BASE, ABOOT_APP0_SIZE, 0xA5U);
    fill_flash(ABOOT_APP1_BASE, ABOOT_APP1_SIZE, 0xA5U);
    fill_flash(ABOOT_APP2_BASE, ABOOT_APP2_SIZE, 0xA5U);
    params[0] = 1U;
    req_len = build_routine(0x01U, 0xFF02U, params, 1U, req);
    TEST_CHECK(uds_test_send_request(req, req_len) == 0);
    TEST_CHECK(uds_test_read_response(&resp) == 0); /* pending */
    TEST_CHECK(uds_test_read_response(&resp) == 0);
    TEST_CHECK(resp.len == 5U && resp.data[0] == 0x71U &&
               resp.data[2] == 0xFFU && resp.data[3] == 0x02U);
    TEST_CHECK(flash_all_value(ABOOT_APP0_BASE, ABOOT_APP0_SIZE, 0xA5U));
    TEST_CHECK(flash_all_value(ABOOT_APP1_BASE, ABOOT_APP1_SIZE, 0xFFU));
    TEST_CHECK(flash_all_value(ABOOT_APP2_BASE, ABOOT_APP2_SIZE, 0xA5U));

    /* Routine parameter validation. */
    params[0] = 3U;
    req_len = build_routine(0x01U, 0xFF00U, params, 1U, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x31U, 0x31U) == 0);
    params[0] = 0U;
    params[1] = 0U;
    req_len = build_routine(0x01U, 0xFF00U, params, 2U, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x31U, 0x13U) == 0);
    req_len = build_routine(0x02U, 0xFF00U, 0, 0U, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x31U, 0x12U) == 0);
    req_len = build_routine(0x01U, 0x1234U, 0, 0U, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x31U, 0x31U) == 0);
    req[0] = 0x31U;
    req[1] = 0x01U;
    req[2] = 0xFFU;
    TEST_CHECK(uds_test_expect_nrc(req, 3U, 0x31U, 0x13U) == 0);

    /* RequestDownload range checks in SBL. */
    req_len = build_request_download(ABOOT_APP0_BASE + 8UL, 16U, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x34U, 0x31U) == 0);
    req_len = build_request_download(ABOOT_PBL_BASE, 16U, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x34U, 0x31U) == 0);
    req_len = build_request_download(ABOOT_PERSIST_ADDR, 16U, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x34U, 0x31U) == 0);
    req_len = build_request_download(ABOOT_APP0_BASE,
                                     ABOOT_APP0_SIZE + 8UL, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x34U, 0x31U) == 0);
    req_len = build_request_download(ABOOT_APP0_BASE, 0U, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x34U, 0x31U) == 0);
    req[1] = 0x01U;
    req_len = 11U;
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x34U, 0x31U) == 0);

    /* Session transition leaves SBL locked and requires security again. */
    req[0] = 0x10U;
    req[1] = 0x01U;
    TEST_CHECK(uds_test_transact(req, 2U, &resp) == 0);
    TEST_CHECK(resp.data[0] == 0x50U && resp.data[1] == 0x01U);
    req_len = build_request_download(ABOOT_APP0_BASE, 16U, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x34U, 0x7FU) == 0);

    req[0] = 0x10U;
    req[1] = 0x02U;
    TEST_CHECK(uds_test_transact(req, 2U, &resp) == 0);
    req_len = build_request_download(ABOOT_APP0_BASE, 16U, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x34U, 0x33U) == 0);
    TEST_CHECK(uds_test_unlock() == 0);

    /* S3 timeout aborts a download in the SBL too. */
    req_len = build_request_download(ABOOT_APP0_BASE, 16U, req);
    TEST_CHECK(uds_test_send_request(req, req_len) == 0);
    TEST_CHECK(uds_test_read_response(&resp) == 0); /* pending */
    TEST_CHECK(uds_test_read_response(&resp) == 0); /* positive */
    TEST_CHECK(flash_service_download_active());
    hal_time_delay_ms(ABOOT_UDS_S3_TIMEOUT_MS + 1U);
    uds_server_poll();
    TEST_CHECK(!flash_service_download_active());
    req[0] = 0x22U;
    req[1] = 0xF1U;
    req[2] = 0x86U;
    TEST_CHECK(uds_test_transact(req, 3U, &resp) == 0);
    TEST_CHECK(resp.len == 4U && resp.data[3] == 0x01U);

    return 0;
}

static int test_sbl_flash_crc_mismatch(void)
{
    uint8_t image[16];
    uint8_t req[64];
    uint8_t corrupted;
    uds_test_message_t resp;
    uint32_t crc;
    uint32_t req_len;
    uint32_t i;

    setup_sbl();
    for (i = 0U; i < sizeof(image); i++) {
        image[i] = (uint8_t)(0x30U + i);
    }
    test_put_le32(&image[0], 0x20008000UL);
    test_put_le32(&image[4], ABOOT_APP0_BASE + 0x101UL);
    crc = crc32_compute(image, sizeof(image));
    TEST_CHECK(boot_mgr_set_upgrade_request(ABOOT_BOOT_REQ_UPGRADE));

    req_len = build_request_download(ABOOT_APP0_BASE, sizeof(image), req);
    TEST_CHECK(uds_test_send_request(req, req_len) == 0);
    TEST_CHECK(uds_test_read_response(&resp) == 0); /* pending */
    TEST_CHECK(uds_test_read_response(&resp) == 0); /* positive */

    /* Send in two 8-byte SF transfers (payload 5+3 etc). */
    req_len = build_transfer(1U, &image[0], 5U, req);
    TEST_CHECK(uds_test_transact(req, req_len, &resp) == 0);
    req_len = build_transfer(2U, &image[5], 5U, req);
    TEST_CHECK(uds_test_transact(req, req_len, &resp) == 0);
    req_len = build_transfer(3U, &image[10], 5U, req);
    TEST_CHECK(uds_test_transact(req, req_len, &resp) == 0);
    req_len = build_transfer(4U, &image[15], 1U, req);
    TEST_CHECK(uds_test_transact(req, req_len, &resp) == 0);
    req_len = build_exit(crc, req);
    TEST_CHECK(uds_test_transact(req, req_len, &resp) == 0);
    TEST_CHECK(resp.data[0] == 0x77U);

    /* Corrupt programmed flash behind the staged CRC. */
    TEST_CHECK(hal_flash_read(ABOOT_APP0_BASE + 8UL, &corrupted, 1U) == 0);
    corrupted ^= 0x01U;
    sim_flash_set(ABOOT_APP0_BASE + 8UL, &corrupted, 1U);

    {
        uint8_t crc_bytes[4];

        test_put_be32(crc_bytes, crc);
        req_len = build_routine(0x01U, 0xFF01U, crc_bytes, 4U, req);
        TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x31U, 0x72U) == 0);
    }
    TEST_CHECK(!test_app_signature_valid(0U));
    {
        uint32_t request = 0U;

        TEST_CHECK(boot_mgr_get_upgrade_request(&request));
        TEST_CHECK(request == ABOOT_BOOT_REQ_UPGRADE);
    }
    return 0;
}

int main(void)
{
    if (test_sbl_download_finalize_reset() != 0) {
        return 1;
    }
    if (test_sbl_erase_and_errors() != 0) {
        return 1;
    }
    if (test_sbl_flash_crc_mismatch() != 0) {
        return 1;
    }
    (void)printf("test_uds_sbl OK\n");
    return 0;
}
