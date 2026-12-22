/*
 * aboot - application-side integration helpers.
 *
 * The application links core/boot_manager.c and calls:
 *   aboot_app_boot_confirm()   once, at least 1 s after start-up.
 *   aboot_app_request_upgrade() when a diagnostic request asks for an update.
 *   aboot_app_request_reset_to_boot() to request flash mode and let the PBL
 *   send the deferred 0x11 positive response after the reset.
 */
#ifndef ABOOT_APP_H
#define ABOOT_APP_H

#include <stdint.h>

void aboot_app_boot_confirm(void);
void aboot_app_request_upgrade(void);
void aboot_app_request_reset_to_boot(uint32_t reset_type);

#endif /* ABOOT_APP_H */
