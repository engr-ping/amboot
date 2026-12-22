/*
 * aboot - BootManager shared by PBL and applications.
 *
 * The structure is placed in the .boot_mgr section so that both the PBL and
 * every application linker script can reserve the same RAM address.  Every
 * control field is stored twice: value and bitwise inverse.
 */
#ifndef ABOOT_BOOT_MANAGER_H
#define ABOOT_BOOT_MANAGER_H

#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint32_t struct_magic;
    uint32_t struct_magic_inv;

    uint32_t upgrade_request;
    uint32_t upgrade_request_inv;

    uint32_t active_app_index;
    uint32_t active_app_index_inv;

    uint32_t attempt_count;
    uint32_t attempt_count_inv;

    uint32_t reset_response;
    uint32_t reset_response_inv;

    uint32_t reserved[6];
} BootManager_t;

/* Defined in core/boot_manager.c, placed in .boot_mgr. */
extern volatile BootManager_t g_boot_mgr;

void boot_mgr_write_pair(volatile uint32_t *field,
                         volatile uint32_t *inv,
                         uint32_t value);

bool boot_mgr_read_pair(const volatile uint32_t *field,
                        const volatile uint32_t *inv,
                        uint32_t *value);

bool boot_mgr_is_valid(void);
void boot_mgr_init(void);
void boot_mgr_init_if_needed(void);

bool boot_mgr_get_upgrade_request(uint32_t *request);
bool boot_mgr_set_upgrade_request(uint32_t request);
bool boot_mgr_get_active_app(uint32_t *index);
bool boot_mgr_set_active_app(uint32_t index);
bool boot_mgr_get_attempt_count(uint32_t *count);
bool boot_mgr_set_attempt_count(uint32_t count);
bool boot_mgr_get_reset_response(uint32_t *response);
bool boot_mgr_set_reset_response(uint32_t response);

void boot_mgr_clear_upgrade_request(void);
void boot_mgr_clear_reset_response(void);
void boot_mgr_reset_attempts(void);

#endif /* ABOOT_BOOT_MANAGER_H */
