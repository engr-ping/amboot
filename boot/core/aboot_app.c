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
     * persistent sector itself. */
    (void)boot_mgr_set_upgrade_request(ABOOT_BOOT_REQ_UPGRADE);
}
