/*
 * amboot (auto mcu bootloader) - BootManager shared by PBL and applications.
 *
 * The structure is placed in the .boot_mgr section so that both the PBL and
 * every application linker script can reserve the same RAM address.  Every
 * control field is stored twice: value and bitwise inverse.
 */
#ifndef AMBOOT_BOOT_MANAGER_H
#define AMBOOT_BOOT_MANAGER_H

#include <stdint.h>
#include <stdbool.h>

/* ------------------------------------------------------------------------- */
/* BootManager contract: values stored in the shared RAM area.               */
/* ------------------------------------------------------------------------- */
#define AMBOOT_BOOT_MGR_STRUCT_MAGIC      0xA5A55A5AUL
#define AMBOOT_BOOT_MGR_STRUCT_MAGIC_INV  (AMBOOT_BOOT_MGR_STRUCT_MAGIC ^ 0xFFFFFFFFUL)

#define AMBOOT_BOOT_REQ_NONE              0x00000000UL
#define AMBOOT_BOOT_REQ_UPGRADE           0x5A5AA5A5UL
#define AMBOOT_BOOT_REQ_UPGRADE_INV       (AMBOOT_BOOT_REQ_UPGRADE ^ 0xFFFFFFFFUL)

/* Pending UDS 0x11 positive response that the PBL sends after resetting into
 * flash mode.  The values are the ECUReset sub-function bytes. */
#define AMBOOT_BOOT_RESET_RSP_NONE        0x00000000UL
#define AMBOOT_BOOT_RESET_RSP_HARD        0x00000001UL
#define AMBOOT_BOOT_RESET_RSP_KEY_OFF_ON  0x00000002UL
#define AMBOOT_BOOT_RESET_RSP_SOFT        0x00000003UL

#define AMBOOT_BOOT_MGR_INVALID_APP       0xFFFFFFFFUL
#define AMBOOT_BOOT_MGR_SIZE              64U

/* Storage bounds, independent of the platform slot count: the PBL app table
 * decides which slots really exist. */
#define AMBOOT_MAX_APPS                   8U
#define AMBOOT_BOOT_MAX_ATTEMPTS          3U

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

/* Defined in common/core/boot_manager.c, placed in .boot_mgr. */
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

#endif /* AMBOOT_BOOT_MANAGER_H */
