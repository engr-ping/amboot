/*
 * aboot - PBL UDS and SBL RAM download tests.
 */
#include "test_common.h"
#include <setjmp.h>
#include "aboot/boot_manager.h"
#include "aboot/crc32.h"
#include "aboot/flash_engine.h"
#include "aboot/sbl_loader.h"
#include "protocol/flash_service.h"
#include "test_uds_util.h"
#include "hal/hal_flash.h"
#include "hal/hal_memory.h"

static jmp_buf s_jmp;
static uint32_t s_hook_pc;
static bool s_hook_reset;

static void control_hook(uint32_t pc, bool reset)
{
    s_hook_pc = pc;
    s_hook_reset = reset;
    (void)longjmp(s_jmp, 1);
}

static void setup_pbl(void)
{
    sim_reset_all();
    sim_flash_reset();
    (void)hal_flash_init();
    (void)app_table_init();
    boot_mgr_init();
    app_table_reset_exhausted();
    uds_server_init();
    uds_test_reset();
    sim_set_control_hook(control_hook);
}

static int enter_programming(void)
{
    uint8_t req[2] = { 0x10U, 0x02U };
    uds_test_message_t resp;

    if (uds_test_transact(req, sizeof(req), &resp) != 0) {
        return -1;
    }
    if ((resp.len != 2U) || (resp.data[0] != 0x50U) ||
        (resp.data[1] != 0x02U)) {
        return -1;
    }
    return 0;
}

static uint32_t build_request_download(uint8_t dformat,
                                       uint8_t alfid,
                                       uint32_t addr,
                                       uint32_t size,
                                       uint8_t *req)
{
    req[0] = 0x34U;
    req[1] = dformat;
    req[2] = alfid;
    test_put_be32(&req[3], addr);
    test_put_be32(&req[7], size);
    return 11U;
}

static uint32_t build_transfer(uint8_t bsc,
                               const uint8_t *data,
                               uint32_t data_len,
                               uint8_t *req)
{
    req[0] = 0x36U;
    req[1] = bsc;
    if (data_len > 0U) {
        memcpy(&req[2], data, data_len);
    }
    return 2U + data_len;
}

static uint32_t build_exit(uint32_t crc, bool has_crc, uint8_t *req)
{
    req[0] = 0x37U;
    if (has_crc) {
        test_put_be32(&req[1], crc);
        return 5U;
    }
    return 1U;
}

static uint32_t build_finalize(const uint8_t *params,
                               uint32_t params_len,
                               uint8_t *req)
{
    req[0] = 0x31U;
    req[1] = 0x01U;
    req[2] = 0xFFU;
    req[3] = 0x01U;
    if (params_len > 0U) {
        memcpy(&req[4], params, params_len);
    }
    return 4U + params_len;
}

static void make_sbl_image(uint8_t *image, uint32_t len, uint32_t pc)
{
    uint32_t i;

    test_put_le32(&image[0], 0x20008000UL);
    test_put_le32(&image[4], pc);
    for (i = 8U; i < len; i++) {
        image[i] = (uint8_t)((i * 11U) ^ 0x3CU);
    }
}

static int test_session_security_dids(void)
{
    uint8_t req[8];
    uds_test_message_t resp;
    uint32_t key;
    uint32_t seed;

    setup_pbl();

    /* TesterPresent and DIDs in default session. */
    req[0] = 0x3EU;
    req[1] = 0x00U;
    TEST_CHECK(uds_test_transact(req, 2U, &resp) == 0);
    TEST_CHECK(resp.len == 2U && resp.data[0] == 0x7EU &&
               resp.data[1] == 0x00U);

    req[0] = 0x22U;
    req[1] = 0xF1U;
    req[2] = 0x86U;
    TEST_CHECK(uds_test_transact(req, 3U, &resp) == 0);
    TEST_CHECK(resp.len == 4U && resp.data[0] == 0x62U &&
               resp.data[1] == 0xF1U && resp.data[2] == 0x86U &&
               resp.data[3] == 0x01U);

    req[0] = 0x22U;
    req[1] = 0xF1U;
    req[2] = 0x90U;
    TEST_CHECK(uds_test_transact(req, 3U, &resp) == 0);
    TEST_CHECK(resp.len == 3U + 17U);
    TEST_CHECK(memcmp(&resp.data[3], "ABOOT000000000001", 17U) == 0);

    req[0] = 0x22U;
    req[1] = 0xF1U;
    req[2] = 0x95U;
    TEST_CHECK(uds_test_transact(req, 3U, &resp) == 0);
    TEST_CHECK(resp.len == 3U + 7U);
    TEST_CHECK(memcmp(&resp.data[3], "S32K144", 7U) == 0);

    req[0] = 0x22U;
    req[1] = 0x12U;
    req[2] = 0x34U;
    TEST_CHECK(uds_test_expect_nrc(req, 3U, 0x22U, 0x31U) == 0);

    req[0] = 0x22U;
    req[1] = 0xF1U;
    TEST_CHECK(uds_test_expect_nrc(req, 2U, 0x22U, 0x13U) == 0);

    req[0] = 0x27U;
    req[1] = 0x01U;
    TEST_CHECK(uds_test_expect_nrc(req, 2U, 0x27U, 0x7FU) == 0);

    /* Enter programming session. */
    TEST_CHECK(enter_programming() == 0);

    /* Seed/key with one bad key before the good one. */
    req[0] = 0x27U;
    req[1] = 0x01U;
    TEST_CHECK(uds_test_transact(req, 2U, &resp) == 0);
    TEST_CHECK(resp.len == 6U && resp.data[0] == 0x67U &&
               resp.data[1] == 0x01U);
    seed = ((uint32_t)resp.data[2] << 24U) |
           ((uint32_t)resp.data[3] << 16U) |
           ((uint32_t)resp.data[4] << 8U) |
           (uint32_t)resp.data[5];
    TEST_CHECK(seed == ABOOT_SECURITY_SEED);

    req[0] = 0x27U;
    req[1] = 0x02U;
    test_put_be32(&req[2], 0UL);
    TEST_CHECK(uds_test_expect_nrc(req, 6U, 0x27U, 0x35U) == 0);

    key = seed ^ ABOOT_SECURITY_KEY_MASK;
    test_put_be32(&req[2], key);
    TEST_CHECK(uds_test_transact(req, 6U, &resp) == 0);
    TEST_CHECK(resp.len == 2U && resp.data[0] == 0x67U &&
               resp.data[1] == 0x02U);

    req[0] = 0x22U;
    req[1] = 0xF1U;
    req[2] = 0x89U;
    TEST_CHECK(uds_test_transact(req, 3U, &resp) == 0);
    TEST_CHECK(resp.len == 8U);
    TEST_CHECK(memcmp(&resp.data[3], "0.1.0", 5U) == 0);

    /* Unsupported session sub-function keeps the current session. */
    req[0] = 0x10U;
    req[1] = 0x04U;
    TEST_CHECK(uds_test_expect_nrc(req, 2U, 0x10U, 0x12U) == 0);

    /* S3 timeout returns to default session and locks security. */
    hal_time_delay_ms(ABOOT_UDS_S3_TIMEOUT_MS + 1U);
    uds_server_poll();
    req[0] = 0x22U;
    req[1] = 0xF1U;
    req[2] = 0x86U;
    TEST_CHECK(uds_test_transact(req, 3U, &resp) == 0);
    TEST_CHECK(resp.len == 4U && resp.data[3] == 0x01U);

    req[0] = 0x34U;
    TEST_CHECK(uds_test_expect_nrc(req, 1U, 0x34U, 0x7FU) == 0);

    req[0] = 0x3EU;
    req[1] = 0x00U;
    TEST_CHECK(uds_test_transact(req, 2U, &resp) == 0);
    TEST_CHECK(resp.len == 2U && resp.data[0] == 0x7EU);

    TEST_CHECK(enter_programming() == 0);
    req[0] = 0x34U;
    TEST_CHECK(uds_test_expect_nrc(req, 1U, 0x34U, 0x33U) == 0);

    /* Return to default session; ECMReset is not available there. */
    req[0] = 0x10U;
    req[1] = 0x01U;
    TEST_CHECK(uds_test_transact(req, 2U, &resp) == 0);
    TEST_CHECK(resp.len == 2U && resp.data[0] == 0x50U &&
               resp.data[1] == 0x01U);
    req[0] = 0x11U;
    req[1] = 0x01U;
    TEST_CHECK(uds_test_expect_nrc(req, 2U, 0x11U, 0x7FU) == 0);

    return 0;
}

static int test_pbl_download_and_jump(void)
{
    uint8_t image[48];
    uint8_t ram[48];
    uint8_t req[64];
    uds_test_message_t resp;
    uint32_t crc;
    uint32_t req_len;
    uint32_t bsc;
    uint32_t offset;
    static const uint8_t chunks[] = { 5U, 5U, 5U, 5U, 5U, 3U };
    uint32_t chunk_index;
    uint32_t irq_before;

    setup_pbl();
    make_sbl_image(image, sizeof(image), ABOOT_SBL_BASE + 0x21UL);
    crc = crc32_compute(image, sizeof(image));

    TEST_CHECK(enter_programming() == 0);
    TEST_CHECK(uds_test_unlock() == 0);

    /* PBL cannot erase executing P-flash. */
    req[0] = 0x31U;
    req[1] = 0x01U;
    req[2] = 0xFFU;
    req[3] = 0x00U;
    TEST_CHECK(uds_test_expect_nrc(req, 4U, 0x31U, 0x22U) == 0);
    req[3] = 0x02U;
    TEST_CHECK(uds_test_expect_nrc(req, 4U, 0x31U, 0x22U) == 0);
    req[2] = 0x12U;
    req[3] = 0x34U;
    TEST_CHECK(uds_test_expect_nrc(req, 4U, 0x31U, 0x31U) == 0);
    req[2] = 0xFFU;
    req[3] = 0x01U;
    req[1] = 0x02U;
    TEST_CHECK(uds_test_expect_nrc(req, 4U, 0x31U, 0x12U) == 0);
    req[1] = 0x01U;
    TEST_CHECK(uds_test_expect_nrc(req, 3U, 0x31U, 0x13U) == 0);

    /* RequestDownload parameter/range checks. */
    req_len = build_request_download(0x00U, 0x44U, 0x20000000UL,
                                     64UL, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x34U, 0x31U) == 0);
    /* App segments are resolved by the SBL table; without a loaded SBL the
     * PBL has no table, so the address is out of range. */
    req_len = build_request_download(0x00U, 0x44U, ABOOT_APP0_BASE,
                                     64UL, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x34U, 0x31U) == 0);
    req_len = build_request_download(0x00U, 0x44U, ABOOT_SBL_BASE + 8UL,
                                     64UL, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x34U, 0x31U) == 0);
    req_len = build_request_download(0x00U, 0x44U, ABOOT_SBL_BASE,
                                     0UL, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x34U, 0x31U) == 0);
    req_len = build_request_download(0x00U, 0x44U, ABOOT_SBL_BASE,
                                     ABOOT_SBL_SIZE + 1UL, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x34U, 0x31U) == 0);
    req_len = build_request_download(0x01U, 0x44U, ABOOT_SBL_BASE,
                                     64UL, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x34U, 0x31U) == 0);
    req[0] = 0x34U;
    req[1] = 0x00U;
    req[2] = 0x44U;
    TEST_CHECK(uds_test_expect_nrc(req, 3U, 0x34U, 0x13U) == 0);

    /* Valid RequestDownload: LFI=0x20, maxBlock=0x0402, no pending. */
    req_len = build_request_download(0x00U, 0x44U, ABOOT_SBL_BASE,
                                     sizeof(image), req);
    TEST_CHECK(uds_test_transact(req, req_len, &resp) == 0);
    TEST_CHECK(resp.len == 4U && resp.data[0] == 0x74U &&
               resp.data[1] == 0x20U && resp.data[2] == 0x04U &&
               resp.data[3] == 0x02U);

    /* Sequence checks before data is complete. */
    req_len = build_exit(0U, false, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x37U, 0x24U) == 0);
    req_len = build_finalize(0, 0U, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x31U, 0x24U) == 0);

    /* Wrong block sequence counter does not advance the transfer. */
    req_len = build_transfer(2U, &image[0], 5U, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x36U, 0x73U) == 0);

    /* First block uses a multi-frame request (20 payload bytes). */
    req_len = build_transfer(1U, &image[0], 20U, req);
    TEST_CHECK(uds_test_transact(req, req_len, &resp) == 0);
    TEST_CHECK(resp.len == 2U && resp.data[0] == 0x76U &&
               resp.data[1] == 0x01U);

    offset = 20U;
    bsc = 2U;
    for (chunk_index = 0U; chunk_index < sizeof(chunks);
         chunk_index++) {
        uint32_t chunk = chunks[chunk_index];

        req_len = build_transfer((uint8_t)bsc, &image[offset], chunk, req);
        TEST_CHECK(uds_test_transact(req, req_len, &resp) == 0);
        TEST_CHECK(resp.len == 2U && resp.data[0] == 0x76U &&
                   resp.data[1] == (uint8_t)bsc);
        offset += chunk;
        bsc++;
    }
    TEST_CHECK(offset == sizeof(image));

    TEST_CHECK(hal_ram_read(ABOOT_SBL_BASE, ram, sizeof(ram)) == 0);
    TEST_CHECK(memcmp(ram, image, sizeof(image)) == 0);
    TEST_CHECK(sbl_loader_get_state() == SBL_LOADER_READY);

    /* TransferExit CRC validation (invalid length, bad CRC, good CRC). */
    req[0] = 0x37U;
    req[1] = 0x00U;
    TEST_CHECK(uds_test_expect_nrc(req, 2U, 0x37U, 0x13U) == 0);
    req_len = build_exit(crc ^ 1UL, true, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x37U, 0x72U) == 0);
    req_len = build_exit(crc, true, req);
    TEST_CHECK(uds_test_transact(req, req_len, &resp) == 0);
    TEST_CHECK(resp.len == 1U && resp.data[0] == 0x77U);

    /* Finalize CRC parameter mismatch is rejected without jumping. */
    {
        uint8_t crc_bytes[4];
        uds_test_message_t bad_resp;

        test_put_be32(crc_bytes, crc ^ 1UL);
        req_len = build_finalize(crc_bytes, 4U, req);
        TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x31U, 0x72U) == 0);
        (void)bad_resp;
    }

    /* Finalize schedules a deferred jump to the validated RAM SBL. */
    req_len = build_finalize(0, 0U, req);
    TEST_CHECK(req_len == 4U);
    s_hook_pc = 0U;
    s_hook_reset = true;
    irq_before = sim_get_irq_disable_count();
    if (setjmp(s_jmp) == 0) {
        uds_test_inject_sf(req, req_len);
        uds_server_poll();
        TEST_CHECK(0); /* must not return without jumping */
    }
    TEST_CHECK(!s_hook_reset);
    TEST_CHECK(s_hook_pc == ABOOT_SBL_BASE + 0x21UL);
    TEST_CHECK(sim_get_last_vtor() == ABOOT_SBL_BASE);
    TEST_CHECK(sim_get_last_msp() == 0x20008000UL);
    TEST_CHECK(sim_get_irq_disable_count() == irq_before + 1U);
    TEST_CHECK(uds_test_read_response(&resp) == 0);
    TEST_CHECK(resp.len == 5U && resp.data[0] == 0x71U &&
               resp.data[1] == 0x01U && resp.data[2] == 0xFFU &&
               resp.data[3] == 0x01U && resp.data[4] == 0x00U);

    /* Finalize with a mismatching CRC parameter is rejected before jump. */
    return 0;
}

static int test_reset_and_abort(void)
{
    uint8_t image[16];
    uint8_t req[64];
    uint8_t payload[8] = { 0U };
    uds_test_message_t resp;
    uint32_t req_len;
    uint32_t reset_before;

    setup_pbl();
    make_sbl_image(image, sizeof(image), ABOOT_SBL_BASE + 0x21UL);
    TEST_CHECK(enter_programming() == 0);
    TEST_CHECK(uds_test_unlock() == 0);

    /* Start a download and let S3 expire: download is aborted/locked. */
    req_len = build_request_download(0x00U, 0x44U, ABOOT_SBL_BASE,
                                     sizeof(image), req);
    TEST_CHECK(uds_test_transact(req, req_len, &resp) == 0);
    TEST_CHECK(resp.data[0] == 0x74U);
    req_len = build_transfer(1U, &image[0], 5U, req);
    TEST_CHECK(uds_test_transact(req, req_len, &resp) == 0);
    TEST_CHECK(flash_service_download_active());
    TEST_CHECK(sbl_loader_get_state() == SBL_LOADER_RECEIVING);

    hal_time_delay_ms(ABOOT_UDS_S3_TIMEOUT_MS + 1U);
    uds_server_poll();
    TEST_CHECK(!flash_service_download_active());
    TEST_CHECK(sbl_loader_get_state() == SBL_LOADER_IDLE);

    TEST_CHECK(enter_programming() == 0);
    TEST_CHECK(uds_test_unlock() == 0);
    req_len = build_transfer(2U, &image[5], 1U, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x36U, 0x24U) == 0);

    /* Oversized TransferData aborts the active download with 0x71. */
    req_len = build_request_download(0x00U, 0x44U, ABOOT_SBL_BASE,
                                     sizeof(payload), req);
    TEST_CHECK(uds_test_transact(req, req_len, &resp) == 0);
    req_len = build_transfer(1U, &image[0], 5U, req);
    TEST_CHECK(uds_test_transact(req, req_len, &resp) == 0);
    req_len = build_transfer(2U, &image[0], 5U, req);
    TEST_CHECK(uds_test_expect_nrc(req, req_len, 0x36U, 0x71U) == 0);
    TEST_CHECK(!flash_service_download_active());

    /* ECUReset: positive response then deferred reset. */
    req[0] = 0x11U;
    req[1] = 0x04U;
    TEST_CHECK(uds_test_expect_nrc(req, 2U, 0x11U, 0x12U) == 0);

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

static int test_routine_precheck(void)
{
    uint8_t req[4];
    uds_test_message_t resp;
    static const uint8_t expect[5] = { 0x71U, 0x01U, 0x02U, 0x03U, 0x00U };

    setup_pbl();

    /* 31 01 02 03 is allowed in the default session without SecurityAccess. */
    req[0] = 0x31U;
    req[1] = 0x01U;
    req[2] = 0x02U;
    req[3] = 0x03U;
    TEST_CHECK(uds_test_transact(req, 4U, &resp) == 0);
    TEST_CHECK(resp.len == 5U && memcmp(resp.data, expect, 5U) == 0);

    /* Same in the extended session. */
    req[0] = 0x10U;
    req[1] = 0x03U;
    TEST_CHECK(uds_test_transact(req, 2U, &resp) == 0);
    TEST_CHECK(resp.len == 2U && resp.data[0] == 0x50U);
    req[0] = 0x31U;
    req[1] = 0x01U;
    req[2] = 0x02U;
    req[3] = 0x03U;
    TEST_CHECK(uds_test_transact(req, 4U, &resp) == 0);
    TEST_CHECK(resp.len == 5U && memcmp(resp.data, expect, 5U) == 0);

    return 0;
}

static int test_pending_reset_response(void)
{
    uds_test_message_t resp;
    uint32_t value = 0U;

    setup_pbl();
    TEST_CHECK(boot_mgr_get_reset_response(&value));
    TEST_CHECK(value == ABOOT_BOOT_RESET_RSP_NONE);

    /* Deferred 0x11 01 response is emitted once on PBL start-up. */
    TEST_CHECK(boot_mgr_set_upgrade_request(ABOOT_BOOT_REQ_UPGRADE));
    TEST_CHECK(boot_mgr_set_reset_response(ABOOT_BOOT_RESET_RSP_HARD));
    uds_server_init();
    TEST_CHECK(uds_test_read_response(&resp) == 0);
    TEST_CHECK(resp.len == 2U && resp.data[0] == 0x51U &&
               resp.data[1] == 0x01U);
    TEST_CHECK(boot_mgr_get_reset_response(&value));
    TEST_CHECK(value == ABOOT_BOOT_RESET_RSP_NONE);
    TEST_CHECK(boot_mgr_get_upgrade_request(&value));
    TEST_CHECK(value == ABOOT_BOOT_REQ_UPGRADE);

    uds_server_init();
    TEST_CHECK(uds_test_read_response(&resp) != 0);

    /* Deferred 0x11 03 response. */
    TEST_CHECK(boot_mgr_set_reset_response(ABOOT_BOOT_RESET_RSP_SOFT));
    uds_server_init();
    TEST_CHECK(uds_test_read_response(&resp) == 0);
    TEST_CHECK(resp.len == 2U && resp.data[0] == 0x51U &&
               resp.data[1] == 0x03U);
    TEST_CHECK(boot_mgr_get_reset_response(&value));
    TEST_CHECK(value == ABOOT_BOOT_RESET_RSP_NONE);

    /* No pending response: start-up stays silent. */
    uds_server_init();
    TEST_CHECK(uds_test_read_response(&resp) != 0);

    return 0;
}

int main(void)
{
    if (test_routine_precheck() != 0) {
        return 1;
    }
    if (test_pending_reset_response() != 0) {
        return 1;
    }
    if (test_session_security_dids() != 0) {
        return 1;
    }
    if (test_pbl_download_and_jump() != 0) {
        return 1;
    }
    if (test_reset_and_abort() != 0) {
        return 1;
    }
    (void)printf("test_uds_pbl OK\n");
    return 0;
}
