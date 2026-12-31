/*
 * amboot (auto mcu bootloader) - optional persistent BootManager mirror tests.
 *
 * This test is compiled with -DAMBOOT_PERSIST_ENABLED=1.
 */
#include "test_common.h"
#include "amboot/amboot_app.h"
#include "amboot/boot_manager.h"
#include "amboot/boot_persist.h"
#include "hal/hal_flash.h"

static void clear_ram_bm(void)
{
    g_bm.struct_magic = 0U;
    g_bm.struct_magic_inv = 0U;
    g_bm.upgrade_request = 0U;
    g_bm.upgrade_request_inv = 0U;
    g_bm.active_app_index = 0U;
    g_bm.active_app_index_inv = 0U;
    g_bm.attempt_count = 0U;
    g_bm.attempt_count_inv = 0U;
}

int main(void)
{
    uint32_t value = 0U;
    uint8_t corrupt = 0x00U;

    sim_reset_all();
    sim_flash_reset();
    TEST_CHECK(hal_flash_init() == 0);

    bm_init();
    TEST_CHECK(app_state_set_active_app(2U));
    TEST_CHECK(app_state_set_attempt_count(3U));
    TEST_CHECK(amboot_boot_set_upgrade_request(AMBOOT_BOOT_REQ_UPGRADE));

    TEST_CHECK(boot_persist_save(2U, 3U));
    TEST_CHECK(boot_persist_is_valid());

    /* Simulate power loss: RAM contents are gone; restore from flash. */
    clear_ram_bm();
    TEST_CHECK(!bm_is_valid());
    TEST_CHECK(boot_persist_load());
    TEST_CHECK(bm_is_valid());
    TEST_CHECK(app_state_get_active_app(&value) && value == 2U);
    TEST_CHECK(app_state_get_attempt_count(&value) && value == 3U);
    TEST_CHECK(amboot_boot_get_upgrade_request(&value) &&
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
