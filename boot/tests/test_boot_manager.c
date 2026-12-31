/*
 * amboot (auto mcu bootloader) - BootManager paired-field tests.
 */
#include "test_common.h"
#include "amboot/amboot_app.h"
#include "amboot/boot_main.h"
#include "amboot/boot_manager.h"

static void clear_bm(void)
{
    g_bm.struct_magic = 0U;
    g_bm.struct_magic_inv = 0U;
    g_bm.upgrade_request = 0U;
    g_bm.upgrade_request_inv = 0U;
    g_bm.active_app_index = 0U;
    g_bm.active_app_index_inv = 0U;
    g_bm.attempt_count = 0U;
    g_bm.attempt_count_inv = 0U;
    g_bm.reset_response = 0U;
    g_bm.reset_response_inv = 0U;
}

static int test_init_and_repair(void)
{
    clear_bm();
    TEST_CHECK(!bm_is_valid());
    boot_state_ensure_initialized();
    TEST_CHECK(bm_is_valid());

    {
        uint32_t value = 0xDEADBEEFUL;
        uint32_t active = 0U;
        uint32_t count = 99U;

        TEST_CHECK(sizeof(BootManager_t) == AMBOOT_BM_SIZE);
        TEST_CHECK(amboot_boot_get_upgrade_request(&value));
        TEST_CHECK(value == AMBOOT_BOOT_REQ_NONE);
        TEST_CHECK(app_state_get_active_app(&active));
        TEST_CHECK(active == AMBOOT_BM_INVALID_APP);
        TEST_CHECK(app_state_get_attempt_count(&count));
        TEST_CHECK(count == 0U);
        TEST_CHECK(amboot_boot_get_reset_response(&value));
        TEST_CHECK(value == AMBOOT_BOOT_RESET_RSP_NONE);
    }

    /* Corrupt one field only: the inverse mismatch invalidates that field and
     * boot_state_ensure_initialized() repairs it without clearing the rest. */
    TEST_CHECK(app_state_set_active_app(2U));
    TEST_CHECK(app_state_set_attempt_count(2U));
    g_bm.upgrade_request = AMBOOT_BOOT_REQ_UPGRADE;
    g_bm.upgrade_request_inv = 0x11111111UL;
    boot_state_ensure_initialized();
    TEST_CHECK(bm_is_valid());

    {
        uint32_t value = 0U;
        uint32_t active = 0U;
        uint32_t count = 0U;

        TEST_CHECK(amboot_boot_get_upgrade_request(&value));
        TEST_CHECK(value == AMBOOT_BOOT_REQ_NONE);
        TEST_CHECK(app_state_get_active_app(&active));
        TEST_CHECK(active == 2U);
        TEST_CHECK(app_state_get_attempt_count(&count));
        TEST_CHECK(count == 2U);
    }

    return 0;
}

static int test_reset_response(void)
{
    uint32_t value = 0U;

    clear_bm();
    bm_init();

    TEST_CHECK(amboot_boot_get_reset_response(&value));
    TEST_CHECK(value == AMBOOT_BOOT_RESET_RSP_NONE);
    TEST_CHECK(amboot_boot_set_reset_response(AMBOOT_BOOT_RESET_RSP_HARD));
    TEST_CHECK(amboot_boot_get_reset_response(&value));
    TEST_CHECK(value == AMBOOT_BOOT_RESET_RSP_HARD);
    TEST_CHECK((g_bm.reset_response ^
                g_bm.reset_response_inv) == 0xFFFFFFFFUL);
    TEST_CHECK(amboot_boot_set_reset_response(AMBOOT_BOOT_RESET_RSP_KEY_OFF_ON));
    TEST_CHECK(amboot_boot_get_reset_response(&value));
    TEST_CHECK(value == AMBOOT_BOOT_RESET_RSP_KEY_OFF_ON);
    TEST_CHECK(amboot_boot_set_reset_response(AMBOOT_BOOT_RESET_RSP_SOFT));
    TEST_CHECK(!amboot_boot_set_reset_response(0x04UL));
    TEST_CHECK(!amboot_boot_set_reset_response(AMBOOT_BOOT_REQ_UPGRADE));
    TEST_CHECK(amboot_boot_get_reset_response(&value));
    TEST_CHECK(value == AMBOOT_BOOT_RESET_RSP_SOFT);
    amboot_boot_clear_reset_response();
    TEST_CHECK(amboot_boot_get_reset_response(&value));
    TEST_CHECK(value == AMBOOT_BOOT_RESET_RSP_NONE);

    /* Pending response is valid only with an active upgrade request. */
    TEST_CHECK(amboot_boot_set_upgrade_request(AMBOOT_BOOT_REQ_UPGRADE));
    TEST_CHECK(amboot_boot_set_reset_response(AMBOOT_BOOT_RESET_RSP_SOFT));
    boot_state_ensure_initialized();
    TEST_CHECK(amboot_boot_get_reset_response(&value));
    TEST_CHECK(value == AMBOOT_BOOT_RESET_RSP_SOFT);

    /* Torn pair is repaired to NONE. */
    g_bm.reset_response_inv = 0U;
    boot_state_ensure_initialized();
    TEST_CHECK(amboot_boot_get_reset_response(&value));
    TEST_CHECK(value == AMBOOT_BOOT_RESET_RSP_NONE);

    /* A stale response without an upgrade request is dropped. */
    TEST_CHECK(amboot_boot_set_reset_response(AMBOOT_BOOT_RESET_RSP_HARD));
    TEST_CHECK(amboot_boot_set_upgrade_request(AMBOOT_BOOT_REQ_NONE));
    boot_state_ensure_initialized();
    TEST_CHECK(amboot_boot_get_reset_response(&value));
    TEST_CHECK(value == AMBOOT_BOOT_RESET_RSP_NONE);

    /* Clearing the upgrade request also clears the pending response. */
    TEST_CHECK(amboot_boot_set_upgrade_request(AMBOOT_BOOT_REQ_UPGRADE));
    TEST_CHECK(amboot_boot_set_reset_response(AMBOOT_BOOT_RESET_RSP_HARD));
    amboot_boot_clear_upgrade_request();
    TEST_CHECK(amboot_boot_get_reset_response(&value));
    TEST_CHECK(value == AMBOOT_BOOT_RESET_RSP_NONE);

    return 0;
}

static int test_pairs_and_limits(void)
{
    uint32_t value = 0U;

    clear_bm();
    bm_init();

    bm_write_pair(&g_bm.attempt_count,
                        &g_bm.attempt_count_inv, 3U);
    TEST_CHECK(g_bm.attempt_count == 3U);
    TEST_CHECK(g_bm.attempt_count_inv == ~3U);
    TEST_CHECK((g_bm.attempt_count ^
                g_bm.attempt_count_inv) == 0xFFFFFFFFUL);
    TEST_CHECK(bm_read_pair(&g_bm.attempt_count,
                                  &g_bm.attempt_count_inv, &value));
    TEST_CHECK(value == 3U);

    /* Torn write simulation. */
    g_bm.attempt_count = 2U;
    TEST_CHECK(!bm_read_pair(&g_bm.attempt_count,
                                   &g_bm.attempt_count_inv, &value));

    TEST_CHECK(app_state_set_attempt_count(3U));
    TEST_CHECK(!app_state_set_attempt_count(AMBOOT_BOOT_MAX_ATTEMPTS + 1UL));
    TEST_CHECK(!app_state_set_active_app(AMBOOT_MAX_APPS));
    TEST_CHECK(app_state_set_active_app(AMBOOT_MAX_APPS - 1U));
    TEST_CHECK(amboot_boot_set_upgrade_request(AMBOOT_BOOT_REQ_UPGRADE));
    TEST_CHECK(!amboot_boot_set_upgrade_request(0x12345678UL));
    TEST_CHECK(amboot_boot_get_upgrade_request(&value));
    TEST_CHECK(value == AMBOOT_BOOT_REQ_UPGRADE);

    amboot_boot_clear_upgrade_request();
    app_state_reset_attempts();
    TEST_CHECK(amboot_boot_get_upgrade_request(&value));
    TEST_CHECK(value == AMBOOT_BOOT_REQ_NONE);
    TEST_CHECK(app_state_get_attempt_count(&value));
    TEST_CHECK(value == 0U);

    return 0;
}

int main(void)
{
    if (test_init_and_repair() != 0) {
        return 1;
    }
    if (test_reset_response() != 0) {
        return 1;
    }
    if (test_pairs_and_limits() != 0) {
        return 1;
    }
    (void)printf("test_boot_manager OK\n");
    return 0;
}
