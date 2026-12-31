/*
 * amboot (auto mcu bootloader) - application-side integration helpers.
 *
 * The application links app/src/svc/amboot/boot_manager.c and
 * app/src/svc/amboot/amboot_app.c, and calls:
 *   amboot_app_boot_confirm()   once, at least 1 s after start-up.
 *   amboot_app_request_upgrade() when a diagnostic request asks for an update.
 *   amboot_app_request_reset_to_boot() to request flash mode and let the PBL
 *   send the deferred 0x11 positive response after the reset.
 */
#ifndef AMBOOT_APP_H
#define AMBOOT_APP_H

#include <stdint.h>
#include <stdbool.h>

/* Pending UDS 0x11 positive response that the PBL sends after resetting into
 * flash mode.  The values are the ECUReset sub-function bytes. */
#define AMBOOT_BOOT_RESET_RSP_NONE        0x00000000UL
#define AMBOOT_BOOT_RESET_RSP_HARD        0x00000001UL
#define AMBOOT_BOOT_RESET_RSP_KEY_OFF_ON  0x00000002UL
#define AMBOOT_BOOT_RESET_RSP_SOFT        0x00000003UL

void amboot_app_boot_confirm(void);
void amboot_app_request_upgrade(void);
void amboot_app_request_reset_to_boot(uint32_t reset_type);

/* Boot interaction state shared with the PBL. */
bool amboot_boot_get_upgrade_request(uint32_t *request);
bool amboot_boot_set_upgrade_request(uint32_t request);
void amboot_boot_clear_upgrade_request(void);
bool amboot_boot_get_reset_response(uint32_t *response);
bool amboot_boot_set_reset_response(uint32_t response);
void amboot_boot_clear_reset_response(void);
void amboot_boot_repair(void);

#endif /* AMBOOT_APP_H */
