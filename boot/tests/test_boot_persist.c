/*
 * amboot (auto mcu bootloader) - optional persistent BootManager mirror tests.
 *
 * This test is compiled with -DAMBOOT_PERSIST_ENABLED=1.
 */
#include "test_common.h"
#include "amboot/boot_manager.h"
#include "amboot/boot_persist.h"
#include "hal/hal_flash.h"

static void clear_ram_boot_mgr(void)
{
    g_boot_mgr.struct_magic = 0U;
    g_boot_mgr.struct_magic_inv = 0U;
    g_boot_mgr.upgrade_request = 0U;
    g_boot_mgr.upgrade_request_inv = 0U;
    g_boot_mgr.active_app_index = 0U;
    g_boot_mgr.active_app_index_inv = 0U;
    g_boot_mgr.attempt_count = 0U;
    g_boot_mgr.attempt_count_inv = 0U;
}

int main(void)
{
    uint32_t value = 0U;
    uint8_t corrupt = 0x00U;

    sim_reset_all();
    sim_flash_reset();
    TEST_CHECK(hal_flash_init() == 0);

    boot_mgr_init();
    TEST_CHECK(boot_mgr_set_active_app(2U));
    TEST_CHECK(boot_mgr_set_attempt_count(3U));
    TEST_CHECK(boot_mgr_set_upgrade_request(AMBOOT_BOOT_REQ_UPGRADE));

    TEST_CHECK(boot_persist_save(2U, 3U));
    TEST_CHECK(boot_persist_is_valid());

    /* Simulate power loss: RAM contents are gone; restore from flash. */
    clear_ram_boot_mgr();
    TEST_CHECK(!boot_mgr_is_valid());
    TEST_CHECK(boot_persist_load());
    TEST_CHECK(boot_mgr_is_valid());
    TEST_CHECK(boot_mgr_get_active_app(&value) && value == 2U);
    TEST_CHECK(boot_mgr_get_attempt_count(&value) && value == 3U);
    TEST_CHECK(boot_mgr_get_upgrade_request(&value) &&
               value == AMBOOT_BOOT_REQ_NONE);

    /* A torn/corrupt persistent image is rejected. */
    sim_flash_set(AMBOOT_PERSIST_ADDR, &corrupt, 1U);
    TEST_CHECK(!boot_persist_is_valid());
    TEST_CHECK(!boot_persist_load());

    TEST_CHECK(boot_persist_erase());
    TEST_CHECK(!boot_persist_is_valid());

    (void)printf("test_boot_persist OK\n");
    return 0;
}
