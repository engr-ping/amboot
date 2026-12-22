/*
 * aboot - boot decision and flash-mode entry.
 *
 * Phase 1 (decision) performs no peripheral initialisation.  Phase 2 is the
 * only place where clocks, pin muxing, communication, watchdog and interrupts
 * are configured.
 */
#include "aboot/boot_main.h"
#include "aboot/aboot_config.h"
#if ABOOT_IS_PBL
#include "aboot/app_table.h"
#include "aboot/boot_jump.h"
#include "aboot/boot_manager.h"
#include "aboot/boot_persist.h"
#include "hal/hal_clock.h"
#include "hal/hal_comm.h"
#include "hal/hal_flash.h"
#include "hal/hal_irq.h"
#include "hal/hal_pinmux.h"
#include "hal/hal_system.h"
#include "hal/hal_time.h"
#include "hal/hal_wdog.h"
#endif
#include "aboot/boot_protocol.h"
#include "aboot/compiler.h"

#if ABOOT_IS_PBL
static bool s_app_table_checked;
static bool s_app_table_ok;

aboot_boot_decision_t boot_decide(uint32_t *app_index)
{
    uint32_t request = ABOOT_BOOT_REQ_NONE;
    uint32_t index = 0U;
    uint32_t attempt_count = 0U;

    if (app_index == 0) {
        return ABOOT_DECISION_FLASH;
    }

    if (!s_app_table_checked) {
        s_app_table_ok = app_table_init();
        s_app_table_checked = true;
    }

    if (!s_app_table_ok) {
        return ABOOT_DECISION_FLASH;
    }

    if (boot_mgr_get_upgrade_request(&request) &&
        (request == ABOOT_BOOT_REQ_UPGRADE)) {
        return ABOOT_DECISION_FLASH;
    }

    for (;;) {
        int32_t selected = app_select_candidate(&index, &attempt_count);

        if (selected < 0) {
            return ABOOT_DECISION_FLASH;
        }

        if (attempt_count >= ABOOT_BOOT_MAX_ATTEMPTS) {
            app_mark_exhausted(index);
            continue;
        }

        if (!boot_mgr_set_attempt_count(attempt_count + 1U)) {
            return ABOOT_DECISION_FLASH;
        }

        if (!boot_mgr_set_active_app(index)) {
            return ABOOT_DECISION_FLASH;
        }

        *app_index = index;
        return ABOOT_DECISION_JUMP;
    }
}

void boot_flash_mode_init(void)
{
    hal_clock_init();
    hal_pinmux_init();
    hal_time_init();
    hal_irq_init();
    (void)hal_flash_init();
    (void)hal_comm_init();
    hal_wdog_init();
}
hal_comm_frame_t frame;
void boot_flash_mode_loop(void)
{
    static uint8_t s_tx_cnt = 0U;   /* first payload byte: CNT++ (wraps at 255) */

    boot_protocol_init();
    frame.id = ABOOT_CAN_RESPONSE_ID;
    frame.dlc = 8U;  /* Example: set data length code to 8 bytes */
    frame.data[1] = 0xAA;
    frame.data[2] = 0x55;
    frame.data[3] = 0xFF;
    frame.data[4] = 0x11;
    frame.data[5] = 0x22;
    frame.data[6] = 0x33;
    frame.data[7] = 0x44;
    for (;;) {
        hal_wdog_feed();
        boot_protocol_poll();
        frame.data[0] = s_tx_cnt;
        s_tx_cnt++;
        //hal_comm_send(&frame,10);
        hal_time_delay_ms(2);
    }
}

void boot_main(void)
{
    uint32_t app_index = 0U;
    aboot_boot_decision_t decision;

    if (!boot_mgr_is_valid()) {
#if ABOOT_PERSIST_ENABLED
        (void)boot_persist_load();
#endif
    }
    boot_mgr_init_if_needed();
    hal_retention_prepare();

    decision = boot_decide(&app_index);
    if (decision == ABOOT_DECISION_JUMP) {
        if (boot_jump_to_app(app_index) == 0) {
            /* The jump never returns on success. */
        }
    }

    boot_flash_mode_init();
    boot_flash_mode_loop();

    for (;;) {
        /* Defensive: boot_flash_mode_loop() never returns. */
    }
}

/* Weak defaults allow the boot core to be linked without an L4 protocol
 * (for example in unit tests).  The UDS layer provides strong definitions. */
ABOOT_WEAK void boot_protocol_init(void)
{
}

ABOOT_WEAK void boot_protocol_poll(void)
{
    hal_wdog_feed();
}

#endif /* ABOOT_IS_PBL */
