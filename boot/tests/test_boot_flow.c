/*
 * amboot (auto mcu bootloader) - boot decision, zero-peripheral normal path and flash-mode init.
 */
#include "test_common.h"
#include <setjmp.h>
#include "amboot/amboot_app.h"
#include "amboot/boot_jump.h"
#include "amboot/boot_main.h"
#include "amboot/boot_manager.h"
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

int main(void)
{
    uint32_t index = 99U;
    uint32_t value = 0U;
    const AppDescriptor_t *desc0;
    const AppDescriptor_t *desc1;

    sim_reset_all();
    sim_flash_reset();
    TEST_CHECK(hal_flash_init() == 0);
    TEST_CHECK(app_table_init());
    desc0 = app_table_get(0U);
    desc1 = app_table_get(1U);
    TEST_CHECK(desc0 != 0 && desc1 != 0);

    sim_set_control_hook(control_hook);

    /* Normal boot: valid APP0, attempt_count incremented, zero peripheral init. */
    app_table_reset_exhausted();
    boot_mgr_init();
    test_install_app(0U);
    {
        uint32_t c0 = sim_get_clock_init_count();
        uint32_t p0 = sim_get_pinmux_init_count();
        uint32_t u0 = sim_get_comm_init_count();
        uint32_t w0 = sim_get_wdog_init_count();
        uint32_t wd0 = sim_get_wdog_disable_count();
        uint32_t i0 = sim_get_irq_init_count();
        uint32_t t0 = sim_get_time_init_count();

        uint32_t busy0 = sim_get_busy_delay_ms();

        s_hook_pc = 0U;
        s_hook_reset = true;
        if (setjmp(s_jmp) == 0) {
            boot_main();
            TEST_CHECK(0);
        }

        TEST_CHECK(!s_hook_reset);
        TEST_CHECK(s_hook_pc == desc0->base_addr + 0x101UL);
        /* The window is AMBOOT_BOOT_WINDOW_MS busy-wait ticks long. */
        TEST_CHECK(sim_get_busy_delay_ms() == busy0 + AMBOOT_BOOT_WINDOW_MS);
        TEST_CHECK(sim_get_last_vtor() == desc0->base_addr);
        TEST_CHECK(sim_get_last_msp() == 0x20008000UL);
        TEST_CHECK(boot_mgr_get_attempt_count(&value) && value == 1U);
        TEST_CHECK(boot_mgr_get_active_app(&value) && value == 0U);
        TEST_CHECK(sim_get_clock_init_count() == c0);
        TEST_CHECK(sim_get_pinmux_init_count() == p0);
        TEST_CHECK(sim_get_comm_init_count() == u0);
        TEST_CHECK(sim_get_wdog_init_count() == w0);
        /* The watchdog is disabled once on PBL entry. */
        TEST_CHECK(sim_get_wdog_disable_count() == wd0 + 1U);
        TEST_CHECK(sim_get_irq_init_count() == i0);
        TEST_CHECK(sim_get_time_init_count() == t0);
    }

    /* App boot confirmation clears attempt_count; upgrade request is paired. */
    TEST_CHECK(boot_mgr_get_attempt_count(&value) && value == 1U);
    amboot_app_boot_confirm();
    TEST_CHECK(boot_mgr_get_attempt_count(&value) && value == 0U);
    amboot_app_request_upgrade();
    TEST_CHECK(boot_mgr_get_upgrade_request(&value));
    TEST_CHECK(value == AMBOOT_BOOT_REQ_UPGRADE);
    TEST_CHECK(boot_mgr_get_reset_response(&value));
    TEST_CHECK(value == AMBOOT_BOOT_RESET_RSP_NONE);

    /* Reset-to-boot records the deferred 0x11 response; a generic upgrade
     * request clears it again. */
    amboot_app_request_reset_to_boot(AMBOOT_BOOT_RESET_RSP_HARD);
    TEST_CHECK(boot_mgr_get_upgrade_request(&value));
    TEST_CHECK(value == AMBOOT_BOOT_REQ_UPGRADE);
    TEST_CHECK(boot_mgr_get_reset_response(&value));
    TEST_CHECK(value == AMBOOT_BOOT_RESET_RSP_HARD);
    amboot_app_request_upgrade();
    TEST_CHECK(boot_mgr_get_reset_response(&value));
    TEST_CHECK(value == AMBOOT_BOOT_RESET_RSP_NONE);
    TEST_CHECK(boot_mgr_set_upgrade_request(AMBOOT_BOOT_REQ_UPGRADE));

    /* Upgrade request enters flash mode without touching app attempts. */
    TEST_CHECK(boot_decide(&index) == AMBOOT_DECISION_FLASH);
    TEST_CHECK(boot_mgr_get_attempt_count(&value) && value == 0U);

    /* State machine: no request during the window, so the decision is taken
     * on the tick after AMBOOT_BOOT_WINDOW_MS window ticks. */
    {
        uint32_t i;

        app_table_reset_exhausted();
        boot_mgr_init();
        test_install_app(0U);
        boot_main_init();
        for (i = 0U; i < AMBOOT_BOOT_WINDOW_MS; i++) {
            boot_main_step();
            TEST_CHECK(boot_main_get_state() == AMBOOT_BOOT_STATE_WINDOW);
        }
        TEST_CHECK(boot_mgr_get_attempt_count(&value) && value == 0U);

        s_hook_pc = 0U;
        s_hook_reset = true;
        if (setjmp(s_jmp) == 0) {
            boot_main_step();          /* decision: jump to APP0 */
            TEST_CHECK(0);
        }
        TEST_CHECK(!s_hook_reset);
        TEST_CHECK(s_hook_pc == desc0->base_addr + 0x101UL);
        TEST_CHECK(boot_mgr_get_attempt_count(&value) && value == 1U);
    }

    /* An upgrade request seen inside the window enters flash mode at once,
     * without counting an application attempt. */
    {
        uint32_t c0;
        uint32_t t0;

        app_table_reset_exhausted();
        boot_mgr_init();
        test_install_app(0U);
        boot_main_init();
        boot_main_step();
        TEST_CHECK(boot_mgr_set_upgrade_request(AMBOOT_BOOT_REQ_UPGRADE));
        c0 = sim_get_clock_init_count();
        t0 = sim_get_time_init_count();
        boot_main_step();
        TEST_CHECK(boot_main_get_state() == AMBOOT_BOOT_STATE_FLASH);
        TEST_CHECK(sim_get_clock_init_count() == c0 + 1U);
        TEST_CHECK(sim_get_time_init_count() == t0 + 1U);
        TEST_CHECK(boot_mgr_get_attempt_count(&value) && value == 0U);
    }

    /* Third failure (stored count 3) marks APP0 exhausted and falls to APP1. */
    app_table_reset_exhausted();
    boot_mgr_init();
    test_install_app(0U);
    test_install_app(1U);
    TEST_CHECK(boot_mgr_set_active_app(0U));
    TEST_CHECK(boot_mgr_set_attempt_count(AMBOOT_BOOT_MAX_ATTEMPTS));
    index = 99U;
    TEST_CHECK(boot_decide(&index) == AMBOOT_DECISION_JUMP);
    TEST_CHECK(index == 1U);
    TEST_CHECK(app_is_exhausted(0U));
    TEST_CHECK(!app_is_exhausted(1U));
    TEST_CHECK(boot_mgr_get_active_app(&value) && value == 1U);
    TEST_CHECK(boot_mgr_get_attempt_count(&value) && value == 1U);
    TEST_CHECK(boot_mgr_get_upgrade_request(&value));
    TEST_CHECK(value == AMBOOT_BOOT_REQ_NONE);

    /* Second failure increments to the final attempt. */
    app_table_reset_exhausted();
    boot_mgr_init();
    TEST_CHECK(boot_mgr_set_active_app(0U));
    TEST_CHECK(boot_mgr_set_attempt_count(2U));
    index = 99U;
    TEST_CHECK(boot_decide(&index) == AMBOOT_DECISION_JUMP);
    TEST_CHECK(index == 0U);
    TEST_CHECK(boot_mgr_get_attempt_count(&value) && value == 3U);

    /* No candidates -> stay in flash mode. */
    app_table_reset_exhausted();
    boot_mgr_init();
    sim_flash_reset();
    index = 99U;
    TEST_CHECK(boot_decide(&index) == AMBOOT_DECISION_FLASH);
    TEST_CHECK(index == 99U);

    /* Exhausted only valid app -> flash mode and slot marked exhausted. */
    app_table_reset_exhausted();
    boot_mgr_init();
    test_install_app(0U);
    test_remove_app_signature(1U);
    test_remove_app_signature(2U);
    TEST_CHECK(boot_mgr_set_active_app(0U));
    TEST_CHECK(boot_mgr_set_attempt_count(AMBOOT_BOOT_MAX_ATTEMPTS));
    index = 99U;
    TEST_CHECK(boot_decide(&index) == AMBOOT_DECISION_FLASH);
    TEST_CHECK(app_is_exhausted(0U));

    /* Flash-mode init is the single peripheral init point. */
    {
        uint32_t c0 = sim_get_clock_init_count();
        uint32_t p0 = sim_get_pinmux_init_count();
        uint32_t u0 = sim_get_comm_init_count();
        uint32_t w0 = sim_get_wdog_init_count();
        uint32_t i0 = sim_get_irq_init_count();
        uint32_t t0 = sim_get_time_init_count();

        boot_flash_mode_init();
        TEST_CHECK(sim_get_clock_init_count() == c0 + 1U);
        TEST_CHECK(sim_get_pinmux_init_count() == p0 + 1U);
        TEST_CHECK(sim_get_comm_init_count() == u0 + 1U);
        TEST_CHECK(sim_get_wdog_init_count() == w0 + 1U);
        TEST_CHECK(sim_get_irq_init_count() == i0 + 1U);
        TEST_CHECK(sim_get_time_init_count() == t0 + 1U);
    }

    (void)printf("test_boot_flow OK\n");
    return 0;
}
