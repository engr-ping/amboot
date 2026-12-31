/*
 * amboot (auto mcu bootloader) - application-side integration helpers and
 * upgrade/reset boot-interaction semantics.
 */
#include "amboot/amboot_app.h"
#include "amboot/boot_manager.h"

static bool amboot_boot_reset_response_valid(uint32_t response)
{
    return (response == AMBOOT_BOOT_RESET_RSP_NONE) ||
           (response == AMBOOT_BOOT_RESET_RSP_HARD) ||
           (response == AMBOOT_BOOT_RESET_RSP_KEY_OFF_ON) ||
           (response == AMBOOT_BOOT_RESET_RSP_SOFT);
}

bool amboot_boot_get_upgrade_request(uint32_t *request)
{
    return bm_read_pair(&g_bm.upgrade_request,
                        &g_bm.upgrade_request_inv,
                        request);
}

bool amboot_boot_set_upgrade_request(uint32_t request)
{
    bool ok = false;

    if ((request == AMBOOT_BOOT_REQ_NONE) ||
        (request == AMBOOT_BOOT_REQ_UPGRADE)) {
        bm_write_pair(&g_bm.upgrade_request,
                      &g_bm.upgrade_request_inv,
                      request);
        ok = true;
    }

    return ok;
}

void amboot_boot_clear_upgrade_request(void)
{
    (void)amboot_boot_set_upgrade_request(AMBOOT_BOOT_REQ_NONE);
    amboot_boot_clear_reset_response();
}

bool amboot_boot_get_reset_response(uint32_t *response)
{
    return bm_read_pair(&g_bm.reset_response,
                        &g_bm.reset_response_inv,
                        response);
}

bool amboot_boot_set_reset_response(uint32_t response)
{
    bool ok = false;

    if (amboot_boot_reset_response_valid(response)) {
        bm_write_pair(&g_bm.reset_response,
                      &g_bm.reset_response_inv,
                      response);
        ok = true;
    }

    return ok;
}

void amboot_boot_clear_reset_response(void)
{
    (void)amboot_boot_set_reset_response(AMBOOT_BOOT_RESET_RSP_NONE);
}

void amboot_boot_repair(void)
{
    uint32_t value = 0U;
    bool upgrade_requested = false;

    if (!bm_is_valid()) {
        bm_init();
        return;
    }

    if (!bm_read_pair(&g_bm.upgrade_request,
                      &g_bm.upgrade_request_inv,
                      &value)) {
        bm_write_pair(&g_bm.upgrade_request,
                      &g_bm.upgrade_request_inv,
                      AMBOOT_BOOT_REQ_NONE);
    } else if ((value != AMBOOT_BOOT_REQ_NONE) &&
               (value != AMBOOT_BOOT_REQ_UPGRADE)) {
        bm_write_pair(&g_bm.upgrade_request,
                      &g_bm.upgrade_request_inv,
                      AMBOOT_BOOT_REQ_NONE);
    } else {
        upgrade_requested = (value == AMBOOT_BOOT_REQ_UPGRADE);
    }

    if (!bm_read_pair(&g_bm.reset_response,
                      &g_bm.reset_response_inv,
                      &value)) {
        bm_write_pair(&g_bm.reset_response,
                      &g_bm.reset_response_inv,
                      AMBOOT_BOOT_RESET_RSP_NONE);
    } else if (!amboot_boot_reset_response_valid(value) ||
               !upgrade_requested) {
        bm_write_pair(&g_bm.reset_response,
                      &g_bm.reset_response_inv,
                      AMBOOT_BOOT_RESET_RSP_NONE);
    } else {
        /* Value is acceptable. */
    }
}

void amboot_app_boot_confirm(void)
{
    /* The application has survived its start-up window.  Clear the single
     * failure counter.  The PBL increments it again before the next jump. */
    bm_write_pair(&g_bm.attempt_count,
                  &g_bm.attempt_count_inv,
                  0U);
}

void amboot_app_request_upgrade(void)
{
    amboot_app_request_reset_to_boot(AMBOOT_BOOT_RESET_RSP_NONE);
}

void amboot_app_request_reset_to_boot(uint32_t reset_type)
{
    /* A debugger can start the APP directly. Without a valid header the
     * PBL would rebuild the shared area and discard the request on reset. */
    if (!bm_is_valid()) {
        bm_init();
    }

    /* Publish the pending 0x11 response before the upgrade request so that the
     * PBL sees a complete request once it enters flash mode. */
    if (!amboot_boot_set_reset_response(reset_type)) {
        amboot_boot_clear_reset_response();
    }
    (void)amboot_boot_set_upgrade_request(AMBOOT_BOOT_REQ_UPGRADE);
}
