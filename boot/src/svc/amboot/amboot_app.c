/*
 * amboot (auto mcu bootloader) - application-side integration helpers.
 */
#include "amboot/amboot_app.h"
#include "amboot/boot_manager.h"

void amboot_app_boot_confirm(void)
{
    /* The application has survived its start-up window.  Clear the single
     * failure counter.  The PBL increments it again before the next jump. */
    (void)boot_mgr_set_attempt_count(0U);
}

void amboot_app_request_upgrade(void)
{
    amboot_app_request_reset_to_boot(AMBOOT_BOOT_RESET_RSP_NONE);
}

void amboot_app_request_reset_to_boot(uint32_t reset_type)
{
    /* A debugger can start the APP directly. Without a valid header the
     * PBL would rebuild the shared area and discard the request on reset. */
    boot_mgr_init_if_needed();

    /* Publish the pending 0x11 response before the upgrade request so that the
     * PBL sees a complete request once it enters flash mode. */
    if (!boot_mgr_set_reset_response(reset_type)) {
        boot_mgr_clear_reset_response();
    }
    (void)boot_mgr_set_upgrade_request(AMBOOT_BOOT_REQ_UPGRADE);
}
