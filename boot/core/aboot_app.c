/*
 * aboot - application-side integration helpers.
 */
#include "aboot/aboot_app.h"
#include "aboot/aboot_config.h"
#include "aboot/boot_manager.h"

void aboot_app_boot_confirm(void)
{
    /* The application has survived its start-up window.  Clear the single
     * failure counter.  The PBL increments it again before the next jump. */
    (void)boot_mgr_set_attempt_count(0U);
}

void aboot_app_request_upgrade(void)
{
    /* The next reset enters flash mode.  The application must not erase the
     * persistent sector itself.  A generic jump has no deferred 0x11
     * response, so discard any stale pending response. */
    boot_mgr_clear_reset_response();
    (void)boot_mgr_set_upgrade_request(ABOOT_BOOT_REQ_UPGRADE);
}

void aboot_app_request_reset_to_boot(uint32_t reset_type)
{
    /* Publish the pending 0x11 response before the upgrade request so that the
     * PBL sees a complete request once it enters flash mode. */
    if (!boot_mgr_set_reset_response(reset_type)) {
        boot_mgr_clear_reset_response();
    }
    (void)boot_mgr_set_upgrade_request(ABOOT_BOOT_REQ_UPGRADE);
}
