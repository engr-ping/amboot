/*
 * amboot (auto mcu bootloader) - application jump contract.
 */
#ifndef AMBOOT_BOOT_JUMP_H
#define AMBOOT_BOOT_JUMP_H

#include <stdint.h>

/* Validates the application vector table and transfers control.  Returns a
 * negative value if the vector table is invalid; on success it does not
 * return. */
int boot_jump_to_app(uint32_t app_index);

#endif /* AMBOOT_BOOT_JUMP_H */
