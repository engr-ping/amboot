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
hal_comm_frame_t frame;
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
}

/* One flash-mode tick: feed the watchdog, poll the protocol. */
void boot_flash_mode_step(void)
{
    static uint8_t s_tx_cnt = 0U;   /* first payload byte: CNT++ (wraps at 255) */

    hal_wdog_feed();
    boot_protocol_poll();
    frame.data[0] = s_tx_cnt;
    s_tx_cnt++;
    //hal_comm_send(&frame,10);
}

static aboot_boot_state_t s_state;
static uint32_t s_window_ticks;
static uint32_t s_app_index;
static bool s_flash_started;

static bool boot_flash_requested(void)
{
    uint32_t request = ABOOT_BOOT_REQ_NONE;

    return boot_mgr_get_upgrade_request(&request) &&
           (request == ABOOT_BOOT_REQ_UPGRADE);
}

void boot_main_init(void)
{
    s_state = ABOOT_BOOT_STATE_WINDOW;
    s_window_ticks = 0U;
    s_app_index = 0U;
    s_flash_started = false;
}

aboot_boot_state_t boot_main_get_state(void)
{
    return s_state;
}

/* Window (ticks 1..ABOOT_BOOT_WINDOW_MS): a flash request goes straight to
 * flash mode.  After the window the normal decision runs once: jump, or flash
 * mode when no candidate is left. */
void boot_main_step(void)
{
    if (s_state == ABOOT_BOOT_STATE_WINDOW) {
        if (boot_flash_requested()) {
            s_state = ABOOT_BOOT_STATE_FLASH;
        } else if (s_window_ticks >= ABOOT_BOOT_WINDOW_MS) {
            if (boot_decide(&s_app_index) == ABOOT_DECISION_JUMP) {
                /* The jump never returns on success. */
                (void)boot_jump_to_app(s_app_index);
            }
            s_state = ABOOT_BOOT_STATE_FLASH;
        } else {
            s_window_ticks++;
        }
    }

    if (s_state == ABOOT_BOOT_STATE_FLASH) {
        if (!s_flash_started) {
            boot_flash_mode_init();
            s_flash_started = true;
        }
        boot_flash_mode_step();
    }
}

void boot_main(void)
{
    if (!boot_mgr_is_valid()) {
#if ABOOT_PERSIST_ENABLED
        (void)boot_persist_load();
#endif
    }
    boot_mgr_init_if_needed();
    hal_retention_prepare();

    boot_main_init();
    for (;;) {
        boot_main_step();
        if (boot_main_get_state() == ABOOT_BOOT_STATE_FLASH) {
            hal_time_delay_ms(1U);     /* time base is up in flash mode */
        } else {
            hal_busy_delay_ms(1U);     /* core-only delay before flash mode */
        }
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
