/*
 * amboot (auto mcu bootloader) - BootManager paired-field tests.
 */
#include "test_common.h"
#include "amboot/boot_manager.h"

static void clear_boot_mgr(void)
{
    g_boot_mgr.struct_magic = 0U;
    g_boot_mgr.struct_magic_inv = 0U;
    g_boot_mgr.upgrade_request = 0U;
    g_boot_mgr.upgrade_request_inv = 0U;
    g_boot_mgr.active_app_index = 0U;
    g_boot_mgr.active_app_index_inv = 0U;
    g_boot_mgr.attempt_count = 0U;
    g_boot_mgr.attempt_count_inv = 0U;
    g_boot_mgr.reset_response = 0U;
    g_boot_mgr.reset_response_inv = 0U;
}

static int test_init_and_repair(void)
{
    clear_boot_mgr();
    TEST_CHECK(!boot_mgr_is_valid());
    boot_mgr_init_if_needed();
    TEST_CHECK(boot_mgr_is_valid());

    {
        uint32_t value = 0xDEADBEEFUL;
        uint32_t active = 0U;
        uint32_t count = 99U;

        TEST_CHECK(sizeof(BootManager_t) == AMBOOT_BOOT_MGR_SIZE);
        TEST_CHECK(boot_mgr_get_upgrade_request(&value));
        TEST_CHECK(value == AMBOOT_BOOT_REQ_NONE);
        TEST_CHECK(boot_mgr_get_active_app(&active));
        TEST_CHECK(active == AMBOOT_BOOT_MGR_INVALID_APP);
        TEST_CHECK(boot_mgr_get_attempt_count(&count));
        TEST_CHECK(count == 0U);
        TEST_CHECK(boot_mgr_get_reset_response(&value));
        TEST_CHECK(value == AMBOOT_BOOT_RESET_RSP_NONE);
    }

    /* Corrupt one field only: the inverse mismatch invalidates that field and
     * boot_mgr_init_if_needed() repairs it without clearing the rest. */
    TEST_CHECK(boot_mgr_set_active_app(2U));
    TEST_CHECK(boot_mgr_set_attempt_count(2U));
    g_boot_mgr.upgrade_request = AMBOOT_BOOT_REQ_UPGRADE;
    g_boot_mgr.upgrade_request_inv = 0x11111111UL;
    boot_mgr_init_if_needed();
    TEST_CHECK(boot_mgr_is_valid());

    {
        uint32_t value = 0U;
        uint32_t active = 0U;
        uint32_t count = 0U;

        TEST_CHECK(boot_mgr_get_upgrade_request(&value));
        TEST_CHECK(value == AMBOOT_BOOT_REQ_NONE);
        TEST_CHECK(boot_mgr_get_active_app(&active));
        TEST_CHECK(active == 2U);
        TEST_CHECK(boot_mgr_get_attempt_count(&count));
        TEST_CHECK(count == 2U);
    }

    return 0;
}

static int test_reset_response(void)
{
    uint32_t value = 0U;

    clear_boot_mgr();
    boot_mgr_init();

    TEST_CHECK(boot_mgr_get_reset_response(&value));
    TEST_CHECK(value == AMBOOT_BOOT_RESET_RSP_NONE);
    TEST_CHECK(boot_mgr_set_reset_response(AMBOOT_BOOT_RESET_RSP_HARD));
    TEST_CHECK(boot_mgr_get_reset_response(&value));
    TEST_CHECK(value == AMBOOT_BOOT_RESET_RSP_HARD);
    TEST_CHECK((g_boot_mgr.reset_response ^
                g_boot_mgr.reset_response_inv) == 0xFFFFFFFFUL);
    TEST_CHECK(boot_mgr_set_reset_response(AMBOOT_BOOT_RESET_RSP_KEY_OFF_ON));
    TEST_CHECK(boot_mgr_get_reset_response(&value));
    TEST_CHECK(value == AMBOOT_BOOT_RESET_RSP_KEY_OFF_ON);
    TEST_CHECK(boot_mgr_set_reset_response(AMBOOT_BOOT_RESET_RSP_SOFT));
    TEST_CHECK(!boot_mgr_set_reset_response(0x04UL));
    TEST_CHECK(!boot_mgr_set_reset_response(AMBOOT_BOOT_REQ_UPGRADE));
    TEST_CHECK(boot_mgr_get_reset_response(&value));
    TEST_CHECK(value == AMBOOT_BOOT_RESET_RSP_SOFT);
    boot_mgr_clear_reset_response();
    TEST_CHECK(boot_mgr_get_reset_response(&value));
    TEST_CHECK(value == AMBOOT_BOOT_RESET_RSP_NONE);

    /* Pending response is valid only with an active upgrade request. */
    TEST_CHECK(boot_mgr_set_upgrade_request(AMBOOT_BOOT_REQ_UPGRADE));
    TEST_CHECK(boot_mgr_set_reset_response(AMBOOT_BOOT_RESET_RSP_SOFT));
    boot_mgr_init_if_needed();
    TEST_CHECK(boot_mgr_get_reset_response(&value));
    TEST_CHECK(value == AMBOOT_BOOT_RESET_RSP_SOFT);

    /* Torn pair is repaired to NONE. */
    g_boot_mgr.reset_response_inv = 0U;
    boot_mgr_init_if_needed();
    TEST_CHECK(boot_mgr_get_reset_response(&value));
    TEST_CHECK(value == AMBOOT_BOOT_RESET_RSP_NONE);

    /* A stale response without an upgrade request is dropped. */
    TEST_CHECK(boot_mgr_set_reset_response(AMBOOT_BOOT_RESET_RSP_HARD));
    TEST_CHECK(boot_mgr_set_upgrade_request(AMBOOT_BOOT_REQ_NONE));
    boot_mgr_init_if_needed();
    TEST_CHECK(boot_mgr_get_reset_response(&value));
    TEST_CHECK(value == AMBOOT_BOOT_RESET_RSP_NONE);

    /* Clearing the upgrade request also clears the pending response. */
    TEST_CHECK(boot_mgr_set_upgrade_request(AMBOOT_BOOT_REQ_UPGRADE));
    TEST_CHECK(boot_mgr_set_reset_response(AMBOOT_BOOT_RESET_RSP_HARD));
    boot_mgr_clear_upgrade_request();
    TEST_CHECK(boot_mgr_get_reset_response(&value));
    TEST_CHECK(value == AMBOOT_BOOT_RESET_RSP_NONE);

    return 0;
}

static int test_pairs_and_limits(void)
{
    uint32_t value = 0U;

    clear_boot_mgr();
    boot_mgr_init();

    boot_mgr_write_pair(&g_boot_mgr.attempt_count,
                        &g_boot_mgr.attempt_count_inv, 3U);
    TEST_CHECK(g_boot_mgr.attempt_count == 3U);
    TEST_CHECK(g_boot_mgr.attempt_count_inv == ~3U);
    TEST_CHECK((g_boot_mgr.attempt_count ^
                g_boot_mgr.attempt_count_inv) == 0xFFFFFFFFUL);
    TEST_CHECK(boot_mgr_read_pair(&g_boot_mgr.attempt_count,
                                  &g_boot_mgr.attempt_count_inv, &value));
    TEST_CHECK(value == 3U);

    /* Torn write simulation. */
    g_boot_mgr.attempt_count = 2U;
    TEST_CHECK(!boot_mgr_read_pair(&g_boot_mgr.attempt_count,
                                   &g_boot_mgr.attempt_count_inv, &value));

    TEST_CHECK(boot_mgr_set_attempt_count(3U));
    TEST_CHECK(!boot_mgr_set_attempt_count(AMBOOT_BOOT_MAX_ATTEMPTS + 1UL));
    TEST_CHECK(!boot_mgr_set_active_app(AMBOOT_MAX_APPS));
    TEST_CHECK(boot_mgr_set_active_app(AMBOOT_MAX_APPS - 1U));
    TEST_CHECK(boot_mgr_set_upgrade_request(AMBOOT_BOOT_REQ_UPGRADE));
    TEST_CHECK(!boot_mgr_set_upgrade_request(0x12345678UL));
    TEST_CHECK(boot_mgr_get_upgrade_request(&value));
    TEST_CHECK(value == AMBOOT_BOOT_REQ_UPGRADE);

    boot_mgr_clear_upgrade_request();
    boot_mgr_reset_attempts();
    TEST_CHECK(boot_mgr_get_upgrade_request(&value));
    TEST_CHECK(value == AMBOOT_BOOT_REQ_NONE);
    TEST_CHECK(boot_mgr_get_attempt_count(&value));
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
