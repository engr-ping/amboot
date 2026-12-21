/*
 * aboot - application jump contract.
 */
#ifndef ABOOT_BOOT_JUMP_H
#define ABOOT_BOOT_JUMP_H

#include <stdint.h>

/* Validates the application vector table and transfers control.  Returns a
 * negative value if the vector table is invalid; on success it does not
 * return. */
int boot_jump_to_app(uint32_t app_index);

#endif /* ABOOT_BOOT_JUMP_H */
