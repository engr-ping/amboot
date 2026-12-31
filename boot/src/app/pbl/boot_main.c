/*
 * amboot (auto mcu bootloader) - boot decision and flash-mode entry.
 *
 * On entry the watchdog is disabled (it is enabled out of reset), so the
 * normal boot window cannot be reset by it.  Phase 1 (decision) otherwise
 * performs no peripheral initialisation.  Phase 2 is the only place where
 * clocks, pin muxing, communication, watchdog configuration and interrupts
 * are configured.
 */
#include "amboot/boot_main.h"
#include "amboot/ambootcfg.h"
#include "amboot/app_table.h"
#include "amboot/boot_jump.h"
#include "amboot/amboot_app.h"
#include "amboot/boot_manager.h"
#include "amboot/boot_persist.h"
#include "hal/hal_clock.h"
#include "hal/hal_comm.h"
#include "hal/hal_irq.h"
#include "hal/hal_pinmux.h"
#include "hal/hal_system.h"
#include "hal/hal_time.h"
#include "hal/hal_wdog.h"
#include "amboot/boot_protocol.h"
#include "amboot/compiler.h"

hal_comm_frame_t frame;
static bool s_app_table_checked;
static bool s_app_table_ok;

amboot_boot_decision_t boot_decide(uint32_t *app_index)
{
    uint32_t request = AMBOOT_BOOT_REQ_NONE;
    uint32_t index = 0U;
    uint32_t attempt_count = 0U;

    if (app_index == 0) {
        return AMBOOT_DECISION_FLASH;
    }

    if (!s_app_table_checked) {
        s_app_table_ok = app_table_init();
        s_app_table_checked = true;
    }

    if (!s_app_table_ok) {
        return AMBOOT_DECISION_FLASH;
    }

    if (amboot_boot_get_upgrade_request(&request) &&
        (request == AMBOOT_BOOT_REQ_UPGRADE)) {
        return AMBOOT_DECISION_FLASH;
    }

    for (;;) {
        int32_t selected = app_select_candidate(&index, &attempt_count);

        if (selected < 0) {
            return AMBOOT_DECISION_FLASH;
        }

        if (attempt_count >= AMBOOT_BOOT_MAX_ATTEMPTS) {
            app_mark_exhausted(index);
            continue;
        }

        if (!app_state_set_attempt_count(attempt_count + 1U)) {
            return AMBOOT_DECISION_FLASH;
        }

        if (!app_state_set_active_app(index)) {
            return AMBOOT_DECISION_FLASH;
        }

        *app_index = index;
        return AMBOOT_DECISION_JUMP;
    }
}

void boot_flash_mode_init(void)
{
    hal_clock_init();
    hal_pinmux_init();
    hal_time_init();
    hal_irq_init();
    (void)hal_comm_init();
    hal_wdog_init();

    boot_protocol_init();

}
void boot_reset_response(void)
{
    static bool s_reset_sent = false;
    if (s_reset_sent) {
        return;
    }
    s_reset_sent = true;

    frame.id = AMBOOT_CAN_RESPONSE_ID;
    frame.dlc = 8U;  /* Example: set data length code to 8 bytes */
    frame.data[1] = 0x02;
    frame.data[2] = 0x51;
    frame.data[3] = 0x03;
    frame.data[4] = 0x00;
    frame.data[5] = 0x00;
    frame.data[6] = 0x00;
    frame.data[7] = 0x00;
    hal_comm_send(&frame,10);
}

/* One flash-mode tick: feed the watchdog, poll the protocol. */
void boot_flash_mode_step(void)
{
    static uint8_t s_tx_cnt = 0U;   /* first payload byte: CNT++ (wraps at 255) */

    hal_wdog_feed();
    boot_protocol_poll();
    frame.data[0] = s_tx_cnt;
    s_tx_cnt++;
    boot_reset_response();

}

static amboot_boot_state_t s_state;
static uint32_t s_window_ticks;
static uint32_t s_app_index;
static bool s_flash_started;

static bool boot_flash_requested(void)
{
    uint32_t request = AMBOOT_BOOT_REQ_NONE;

    return amboot_boot_get_upgrade_request(&request) &&
           (request == AMBOOT_BOOT_REQ_UPGRADE);
}

void boot_main_init(void)
{
    s_state = AMBOOT_BOOT_STATE_WINDOW;
    s_window_ticks = 0U;
    s_app_index = 0U;
    s_flash_started = false;
}

amboot_boot_state_t boot_main_get_state(void)
{
    return s_state;
}

/* Window (ticks 1..AMBOOT_BOOT_WINDOW_MS): a flash request goes straight to
 * flash mode.  After the window the normal decision runs once: jump, or flash
 * mode when no candidate is left. */
void boot_main_step(void)
{
    if (s_state == AMBOOT_BOOT_STATE_WINDOW) {
        if (boot_flash_requested()) {
            s_state = AMBOOT_BOOT_STATE_FLASH;
        } else if (s_window_ticks >= AMBOOT_BOOT_WINDOW_MS) {
            if (boot_decide(&s_app_index) == AMBOOT_DECISION_JUMP) {
                /* The jump never returns on success. */
                (void)boot_jump_to_app(s_app_index);
            }
            s_state = AMBOOT_BOOT_STATE_FLASH;
        } else {
            s_window_ticks++;
        }
    }

    if (s_state == AMBOOT_BOOT_STATE_FLASH) {
        if (!s_flash_started) {
            boot_flash_mode_init();
            s_flash_started = true;
        }
        boot_flash_mode_step();
    }
}

void boot_state_ensure_initialized(void)
{
    if (!bm_is_valid()) {
        bm_init();
    } else {
        amboot_boot_repair();
        app_state_repair();
    }
}

void boot_main(void)
{
    if (!bm_is_valid()) {
#if AMBOOT_PERSIST_ENABLED
        (void)boot_persist_load();
#endif
    }
    boot_state_ensure_initialized();
    hal_retention_prepare();

    boot_main_init();
    for (;;) {
        boot_main_step();
        if (boot_main_get_state() == AMBOOT_BOOT_STATE_FLASH) {
            hal_time_delay_ms(1U);     /* time base is up in flash mode */
        } else {
            hal_busy_delay_ms(1U);     /* core-only delay before flash mode */
        }
    }
}

/* Weak defaults allow the boot core to be linked without an L4 protocol
 * (for example in unit tests).  The UDS layer provides strong definitions. */
AMBOOT_WEAK void boot_protocol_init(void)
{
}

AMBOOT_WEAK void boot_protocol_poll(void)
{
    hal_wdog_feed();
}

