/*
 * aboot - S32K144 application integration example.
 *
 * The application must:
 *   1. Survive its start-up window (about 1 s) and then call
 *      aboot_app_boot_confirm() exactly once to clear attempt_count.
 *   2. When an update is requested, call app_request_upgrade() (which sets
 *      the upgrade request in the BootManager) and then reset the MCU so the
 *      PBL observes the request and enters flash mode.
 */
#include "aboot/aboot_app.h"

/* Placeholder delay count for ~1 s at the default 8 MHz clock.  It is not
 * cycle-exact; replace it with the application's own timebase/periodic task
 * (e.g. a 1 s timer callback) in production. */
#define APP_BOOT_CONFIRM_DELAY_LOOPS (1000000UL)

void app_request_upgrade(void);

static void app_wait_boot_confirm_window(void)
{
    volatile uint32_t remaining = APP_BOOT_CONFIRM_DELAY_LOOPS;

    while (remaining > 0U) {
        remaining--;
    }
}

int main(void)
{
    /* Wait out the start-up window before confirming a successful boot. */
    app_wait_boot_confirm_window();
    aboot_app_boot_confirm();

    for (;;) {
        /* Application main superloop. */
    }
}

void app_request_upgrade(void)
{
    /* Mark the upgrade request; the caller must then trigger a system reset
     * so the PBL reads the request and enters flash mode. */
    aboot_app_request_upgrade();
}
