/*
 * amboot (auto mcu bootloader) - application-side integration helpers.
 *
 * The application links common/core/boot_manager.c and calls:
 *   amboot_app_boot_confirm()   once, at least 1 s after start-up.
 *   amboot_app_request_upgrade() when a diagnostic request asks for an update.
 *   amboot_app_request_reset_to_boot() to request flash mode and let the PBL
 *   send the deferred 0x11 positive response after the reset.
 */
#ifndef AMBOOT_APP_H
#define AMBOOT_APP_H

#include <stdint.h>

void amboot_app_boot_confirm(void);
void amboot_app_request_upgrade(void);
void amboot_app_request_reset_to_boot(uint32_t reset_type);

#endif /* AMBOOT_APP_H */
