/* Exercise the APP -> PBL -> RAM SBL -> APP path over simulated classic CAN. */
#include <setjmp.h>
#include "test_uds_util.h"
#include "amboot/boot_main.h"
#include "amboot/boot_manager.h"
#include "amboot/crc32.h"
#include "amboot/sbl_loader.h"
#include "pbl/protocol/flash_service.h"
#include "Uds.h"

static jmp_buf s_jump;
static bool s_reset;
static uint32_t s_pc;
static uint8_t s_sbl[AMBOOT_SBL_SIZE];
static uint8_t s_app[384U * 1024U - 8U];
static uint32_t s_sbl_len;
static uint32_t s_app_len;
static const uint8_t session[] = { 0x10, 2 };
static const uint8_t read_fp[] = { 0x22, 0xF1, 7 };
static const uint8_t seed[] = { 0x27, 7 };
static const uint8_t validate[] = { 0x31, 1, 0xFF, 3 };
static const uint8_t erase[] = { 0x31, 1, 0xFF, 0, 0, 0, 0, 0xC0, 0 };
static const uint8_t finalize[] = { 0x31, 1, 0xFF, 1 };
static const uint8_t reset[] = { 0x11, 1 };
static const uint8_t exit_req[] = { 0x37 };
static uint8_t write_fp[33] = { 0x2E, 0xF1, 7, 1, 2, 3, 4 };

static void control_hook(uint32_t pc, bool is_reset)
{
    s_pc = pc;
    s_reset = is_reset;
    longjmp(s_jump, 1);
}

static void setup(void)
{
    sim_reset_all();
    sim_flash_reset();
    hal_flash_init();
    boot_mgr_init();
    app_table_reset_exhausted();
    uds_test_reset();
    sim_set_control_hook(control_hook);
    uds_server_init();
}

static int expect(const uint8_t *req, uint32_t len, const uint8_t *data, uint32_t size)
{
    uds_test_message_t msg;
    TEST_CHECK(uds_test_transact(req, len, &msg) == 0);
    TEST_CHECK(msg.len == size && memcmp(data, msg.data, size) == 0);
    return 0;
}

#define EXPECT(req, ...) TEST_CHECK(expect(req, sizeof(req), (const uint8_t[]){__VA_ARGS__}, \
                                         sizeof((const uint8_t[]){__VA_ARGS__})) == 0)
#define NRC(req, code) TEST_CHECK(uds_test_expect_nrc(req, sizeof(req), (req)[0], code) == 0)

static int enter(void)
{
    uds_test_message_t msg;
    EXPECT(session, 0x50, 2);
    TEST_CHECK(uds_test_transact(read_fp, sizeof(read_fp), &msg) == 0);
    TEST_CHECK(msg.len == 33U && msg.data[0] == 0x62 && msg.data[1] == 0xF1 && msg.data[2] == 7);
    TEST_CHECK(memcmp(msg.data + 3, sim_flash_ptr(AMBOOT_FINGERPRINT_ADDR), 30U) == 0);
    return 0;
}

static int request(uint32_t addr, uint32_t len, uint8_t nrc)
{
    uint8_t req[11] = { 0x34, 0, 0x44 };
    test_put_be32(req + 3U, addr);
    test_put_be32(req + 7U, len);
    if (nrc != 0U) {
        NRC(req, nrc);
    } else {
        EXPECT(req, 0x74, 0x20, 4, 2);
    }
    return 0;
}

static int download(uint32_t addr, const uint8_t *image, uint32_t len)
{
    uint8_t req[1026] = { 0x36, 1 };
    uint32_t offset = 0U;
    TEST_CHECK(request(addr, len, 0U) == 0);
    while (offset < len) {
        uint8_t expected[] = { 0x76, req[1] };
        uint32_t n = len - offset;
        if (n > 1024U) {
            n = 1024U;
        }
        if (offset == 0U && n > 5U) {
            n = 5U; /* exercise cross-block phrase staging */
        }
        memcpy(req + 2U, image + offset, n);
        TEST_CHECK(expect(req, n + 2U, expected, sizeof(expected)) == 0);
        offset += n;
        req[1]++;
    }
    EXPECT(exit_req, 0x77);
    return 0;
}

static int load_sbl(void)
{
    TEST_CHECK(download(AMBOOT_SBL_BASE, s_sbl, s_sbl_len) == 0);
    TEST_CHECK(sbl_loader_api() == NULL);
    EXPECT(validate, 0x71, 1, 0xFF, 3, 0);
    TEST_CHECK(sbl_loader_api() != NULL);
    return 0;
}

static int prepare(void)
{
    uds_test_message_t msg;
    TEST_CHECK(enter() == 0);
    TEST_CHECK(uds_test_unlock() == 0);
    TEST_CHECK(load_sbl() == 0);
    EXPECT(write_fp, 0x6E, 0xF1, 7);
    TEST_CHECK(uds_test_transact(read_fp, sizeof(read_fp), &msg) == 0);
    TEST_CHECK(msg.len == 33U && msg.data[0] == 0x62 && memcmp(msg.data + 1, write_fp + 1, 32U) == 0);
    TEST_CHECK(sim_flash_ptr(AMBOOT_FINGERPRINT_ADDR)[30] == 0xFFU &&
               sim_flash_ptr(AMBOOT_FINGERPRINT_ADDR)[31] == 0xFFU);
    return 0;
}

static int routine(const uint8_t *req, uint32_t len, uint8_t status)
{
    uds_test_message_t msg;
    const uint8_t pending[] = { 0x7F, 0x31, 0x78 };
    const uint8_t result[] = { 0x71, 1, req[2], req[3], status };
    TEST_CHECK(uds_test_send_request(req, len) == 0);
    TEST_CHECK(uds_test_read_response(&msg) == 0);
    TEST_CHECK(msg.len == sizeof(pending) && memcmp(msg.data, pending, sizeof(pending)) == 0);
    TEST_CHECK(uds_test_read_final(&msg) == 0);
    TEST_CHECK(msg.len == sizeof(result) && memcmp(msg.data, result, sizeof(result)) == 0);
    return 0;
}

static int check_crc(uint32_t crc, uint8_t status)
{
    uint8_t req[8] = { 0x31, 1, 2, 2 };
    test_put_be32(req + 4, crc);
    return routine(req, sizeof(req), status);
}

static int test_session_security(void)
{
    const uint8_t present[] = { 0x3E, 0 };
    const uint8_t precheck[] = { 0x31, 1, 2, 3 };
    const uint8_t did[] = { 0x22, 0xF1, 0x86 };
    uint8_t key[18] = { 0x27, 8 };
    uds_test_message_t msg;
    uint32_t i;
    setup();
    EXPECT(precheck, 0x71, 1, 2, 3, 0);
    EXPECT(did, 0x62, 0xF1, 0x86, 1);
    NRC(seed, 0x7F);
    NRC(read_fp, 0x7F);
    EXPECT(session, 0x50, 2);
    NRC(seed, 0x24);
    NRC(write_fp, 0x33);
    TEST_CHECK(enter() == 0);
    NRC(key, 0x24);
    for (i = 1U; i <= 3U; i++) {
        TEST_CHECK(uds_test_transact(seed, sizeof(seed), &msg) == 0);
        TEST_CHECK(msg.len == 18U && msg.data[0] == 0x67 && msg.data[1] == 7);
        memcpy(key + 2, msg.data + 2, 16U);
        NRC(key, (i == 3U) ? 0x36 : 0x35);
    }
    TEST_CHECK(enter() == 0);
    NRC(seed, 0x37);
    sim_time_advance(AMBOOT_SECURITY_DELAY_MS);
    EXPECT(did, 0x62, 0xF1, 0x86, 1);
    TEST_CHECK(enter() == 0 && uds_test_unlock() == 0);
    NRC(erase, 0x22);
    TEST_CHECK(request(AMBOOT_SBL_BASE, 7U, 0x31) == 0);
    TEST_CHECK(request(AMBOOT_SBL_BASE, AMBOOT_SBL_SIZE + 1U, 0x31) == 0);
    TEST_CHECK(request(AMBOOT_SBL_BASE, 64U, 0U) == 0);
    sim_time_advance(4999U);
    EXPECT(present, 0x7E, 0);
    sim_time_advance(4999U);
    uds_server_poll();
    TEST_CHECK(flash_service_download_active());
    sim_time_advance(1U);
    uds_server_poll();
    TEST_CHECK(!flash_service_download_active() && sbl_loader_get_state() == SBL_LOADER_IDLE);
    TEST_CHECK(enter() == 0);
    TEST_CHECK(request(AMBOOT_SBL_BASE, 64U, 0x33) == 0);
    return 0;
}

static int test_errors(void)
{
    uint8_t image[13] = { 0 };
    uint8_t bad_erase[sizeof(erase)];
    const uint8_t wrong_bsc[] = { 0x36, 2, 3 };
    const uint8_t trailer[] = { 0x37, 0, 0, 0, 0 };
    uint8_t corrupt = 0x55U;
    setup();
    TEST_CHECK(enter() == 0 && uds_test_unlock() == 0);
    s_sbl[s_sbl_len - 1U] ^= 1U;
    TEST_CHECK(download(AMBOOT_SBL_BASE, s_sbl, s_sbl_len) == 0);
    EXPECT(validate, 0x71, 1, 0xFF, 3, 1);
    TEST_CHECK(sbl_loader_api() == NULL);
    s_sbl[s_sbl_len - 1U] ^= 1U;
    TEST_CHECK(load_sbl() == 0);
    TEST_CHECK(uds_test_expect_nrc(write_fp, 32U, 0x2E, 0x13) == 0);
    NRC(erase, 0x22);
    TEST_CHECK(prepare() == 0);
    TEST_CHECK(request(AMBOOT_APP0_BASE, 13U, 0x24) == 0);
    memcpy(bad_erase, erase, sizeof(erase));
    bad_erase[4] = 1;
    NRC(bad_erase, 0x31);
    TEST_CHECK(request(AMBOOT_APP0_BASE + 8U, 13U, 0x31) == 0);
    TEST_CHECK(request(AMBOOT_APP0_BASE, sizeof(s_app) + 1U, 0x31) == 0);
    TEST_CHECK(request(AMBOOT_FINGERPRINT_ADDR, 8U, 0x31) == 0);
    TEST_CHECK(routine(erase, sizeof(erase), 0) == 0);
    sim_flash_set(AMBOOT_APP0_BASE, &corrupt, 1U);
    TEST_CHECK(request(AMBOOT_APP0_BASE, 13U, 0x22) == 0);
    TEST_CHECK(routine(erase, sizeof(erase), 0) == 0);
    {
        const uint8_t req[] = { 0x34, 0, 0x44, 0, 0, 0xC0, 0, 0, 0, 0, 13 };
        const uint8_t pending[] = { 0x7F, 0x34, 0x78 };
        const uint8_t ready[] = { 0x74, 0x20, 4, 2 };
        uds_test_message_t msg;
        sim_flash_set_read_delay(2U); /* Full-slot check takes 3072 ms. */
        TEST_CHECK(uds_test_send_request(req, sizeof(req)) == 0);
        sim_flash_set_read_delay(0U);
        for (uint32_t i = 0; i < 2U; i++) {
            TEST_CHECK(uds_test_read_response(&msg) == 0);
            TEST_CHECK(msg.len == sizeof(pending) && memcmp(msg.data, pending, msg.len) == 0);
        }
        TEST_CHECK(uds_test_read_response(&msg) == 0);
        TEST_CHECK(msg.len == sizeof(ready) && memcmp(msg.data, ready, msg.len) == 0);
    }
    NRC(wrong_bsc, 0x73);
    NRC(exit_req, 0x24);
    TEST_CHECK(routine(erase, sizeof(erase), 0) == 0);
    TEST_CHECK(request(AMBOOT_APP0_BASE, 13U, 0U) == 0);
    NRC(exit_req, 0x13);
    NRC(trailer, 0x13);
    TEST_CHECK(routine(erase, sizeof(erase), 0) == 0);
    TEST_CHECK(download(AMBOOT_APP0_BASE, image, sizeof(image)) == 0);
    TEST_CHECK(sim_flash_ptr(AMBOOT_APP0_BASE)[13] == 0xFFU);
    sim_flash_set(AMBOOT_APP0_BASE + 10U, &corrupt, 1U);
    TEST_CHECK(check_crc(crc32_compute(image, sizeof(image)), 1) == 0);
    NRC(finalize, 0x24);
    TEST_CHECK(routine(erase, sizeof(erase), 0) == 0);
    TEST_CHECK(download(AMBOOT_APP0_BASE, image, sizeof(image)) == 0);
    TEST_CHECK(check_crc(crc32_compute(image, sizeof(image)), 0) == 0);
    EXPECT(finalize, 0x71, 1, 0xFF, 1, 1);
    TEST_CHECK(!app_signature_valid(0U));
    NRC(reset, 0x24);
    test_put_le32(image, 0x20008000U);
    test_put_le32(image + 4, AMBOOT_APP0_BASE + 9U);
    TEST_CHECK(routine(erase, sizeof(erase), 0) == 0);
    TEST_CHECK(download(AMBOOT_APP0_BASE, image, sizeof(image)) == 0);
    TEST_CHECK(check_crc(crc32_compute(image, sizeof(image)), 0) == 0);
    sim_flash_set(AMBOOT_FINGERPRINT_ADDR, &corrupt, 1U);
    EXPECT(finalize, 0x71, 1, 0xFF, 1, 1);
    TEST_CHECK(!app_signature_valid(0U));
    sim_flash_reset(); /* simulates unavailable flash driver during erase */
    TEST_CHECK(routine(erase, sizeof(erase), 1) == 0);
    return 0;
}

static int test_app_reset_to_boot(bool direct_start)
{
    const uint8_t app_reset[8] = { 2, 0x11, 2 };
    const uint8_t programming[8] = { 2, 0x10, 2 };
    uds_test_message_t msg;
    uint32_t value;
    setup();
    test_install_app(0U);
    if (direct_start) {
        /* A debugger can enter APP0 without running PBL initialization. */
        g_boot_mgr.struct_magic = 0U;
        g_boot_mgr.struct_magic_inv = 0U;
    } else {
        TEST_CHECK(boot_mgr_set_active_app(0U));
        TEST_CHECK(boot_mgr_set_attempt_count(1U));
    }
    Uds_Init();
    sim_can_inject(UDS_TEST_REQ_ID, app_reset, sizeof(app_reset), false);
    Uds_MainFunction();
    TEST_CHECK(uds_test_read_response(&msg) == 0 && msg.len == 3U && msg.data[2] == 0x24U);
    sim_can_inject(UDS_TEST_REQ_ID, programming, sizeof(programming), false);
    Uds_MainFunction();
    TEST_CHECK(uds_test_read_response(&msg) == 0 && msg.len == 2U &&
               msg.data[0] == 0x50U && msg.data[1] == 2U);
    TEST_CHECK(boot_mgr_get_upgrade_request(&value) && value == AMBOOT_BOOT_REQ_NONE);
    if (setjmp(s_jump) == 0) {
        sim_can_inject(UDS_TEST_REQ_ID, app_reset, sizeof(app_reset), false);
        Uds_MainFunction();
        TEST_CHECK(false);
    }
    TEST_CHECK(s_reset && sim_can_tx_count() == 0U);
    TEST_CHECK(boot_mgr_get_upgrade_request(&value) && value == AMBOOT_BOOT_REQ_UPGRADE);
    boot_mgr_init_if_needed();
    TEST_CHECK(boot_mgr_get_upgrade_request(&value) && value == AMBOOT_BOOT_REQ_UPGRADE);
    if (!direct_start) {
        TEST_CHECK(boot_mgr_get_active_app(&value) && value == 0U);
        TEST_CHECK(boot_mgr_get_attempt_count(&value) && value == 1U);
    }
    boot_main_init();
    boot_main_step();
    TEST_CHECK(boot_main_get_state() == AMBOOT_BOOT_STATE_FLASH);
    TEST_CHECK(uds_test_read_response(&msg) == 0 && msg.len == 2U &&
               msg.data[0] == 0x51U && msg.data[1] == 2U);
    TEST_CHECK(boot_mgr_get_reset_response(&value) && value == AMBOOT_BOOT_RESET_RSP_NONE);
    return 0;
}

static int test_round_trip(void)
{
    uds_test_message_t msg;
    uint32_t value;
    uint8_t guard = 0x5AU;
    TEST_CHECK(test_app_reset_to_boot(false) == 0);
    TEST_CHECK(prepare() == 0);
    sim_flash_set(AMBOOT_APP1_BASE, &guard, 1U);
    TEST_CHECK(routine(erase, sizeof(erase), 0) == 0);
    TEST_CHECK(!app_signature_valid(0U));
    TEST_CHECK(download(AMBOOT_APP0_BASE, s_app, s_app_len) == 0);
    TEST_CHECK(memcmp(sim_flash_ptr(AMBOOT_APP0_BASE), s_app, s_app_len) == 0);
    TEST_CHECK(check_crc(crc32_compute(s_app, s_app_len), 0) == 0);
    TEST_CHECK(!app_signature_valid(0U));
    TEST_CHECK(boot_mgr_set_attempt_count(2U));
    EXPECT(finalize, 0x71, 1, 0xFF, 1, 0);
    TEST_CHECK(test_get_le32(sim_flash_ptr(0x6BFFCU)) == AMBOOT_APP_VALID_MAGIC);
    TEST_CHECK(*sim_flash_ptr(0x6C000U) == guard);
    TEST_CHECK(boot_mgr_get_upgrade_request(&value) && value == AMBOOT_BOOT_REQ_NONE);
    TEST_CHECK(boot_mgr_get_attempt_count(&value) && value == 0U);
    if (setjmp(s_jump) == 0) {
        uds_test_inject_sf(reset, sizeof(reset));
        uds_server_poll();
        TEST_CHECK(false);
    }
    TEST_CHECK(s_reset && uds_test_read_response(&msg) == 0);
    TEST_CHECK(msg.len == 2U && msg.data[0] == 0x51U && msg.data[1] == 1U);
    if (setjmp(s_jump) == 0) {
        boot_main_init();
        for (uint32_t i = 0; i <= AMBOOT_BOOT_WINDOW_MS; i++) {
            boot_main_step();
        }
        TEST_CHECK(false);
    }
    TEST_CHECK(!s_reset && s_pc == test_get_le32(s_app + 4));
    TEST_CHECK(sim_get_last_vtor() == AMBOOT_APP0_BASE);
    return 0;
}

static int read_image(const char *name, uint8_t *image, uint32_t capacity, uint32_t *size)
{
    FILE *file = fopen(name, "rb");
    TEST_CHECK(file != NULL);
    *size = (uint32_t)fread(image, 1U, capacity, file);
    TEST_CHECK(*size >= 8U && fgetc(file) == EOF && !ferror(file));
    TEST_CHECK(fclose(file) == 0);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 3) {
        TEST_CHECK(read_image(argv[1], s_sbl, sizeof(s_sbl), &s_sbl_len) == 0);
        TEST_CHECK(read_image(argv[2], s_app, sizeof(s_app), &s_app_len) == 0);
    } else {
        TEST_CHECK(argc == 1);
        s_sbl_len = 64U;
        test_put_le32(s_sbl, AMBOOT_SBL_API_MAGIC);
        test_put_le32(s_sbl + 4, AMBOOT_SBL_API_VERSION);
        test_put_le32(s_sbl + 8, s_sbl_len);
        for (uint32_t i = SBL_API_IDX_INIT; i < AMBOOT_SBL_API_WORDS; i++) {
            test_put_le32(s_sbl + i * 4U, AMBOOT_SBL_BASE + 49U);
        }
        test_put_le32(s_sbl + 12, crc32_compute(s_sbl, s_sbl_len));
        s_app_len = sizeof(s_app);
        for (uint32_t i = 0; i < s_app_len; i++) {
            s_app[i] = (uint8_t)(i ^ (i >> 11U));
        }
        test_put_le32(s_app, 0x20008000U);
        test_put_le32(s_app + 4, AMBOOT_APP0_BASE + 0x101U);
    }
    TEST_CHECK(test_session_security() == 0);
    TEST_CHECK(test_errors() == 0);
    TEST_CHECK(test_app_reset_to_boot(true) == 0);
    TEST_CHECK(test_round_trip() == 0);
    printf("CAN round trip OK: SBL %u B, APP0 %u B, PC 0x%08X\n",
           (unsigned)s_sbl_len, (unsigned)s_app_len, (unsigned)s_pc);
    return 0;
}
