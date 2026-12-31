/*
 * amboot (auto mcu bootloader) - BootManager shared area.
 *
 * The structure is placed in the .bm section so that both the PBL and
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
#define AMBOOT_BM_STRUCT_MAGIC      0xA5A55A5AUL
#define AMBOOT_BM_STRUCT_MAGIC_INV  (AMBOOT_BM_STRUCT_MAGIC ^ 0xFFFFFFFFUL)

#define AMBOOT_BM_INVALID_APP       0xFFFFFFFFUL
#define AMBOOT_BM_SIZE              64U

/* Upgrade request values stored in g_bm.upgrade_request/_inv. */
#define AMBOOT_BOOT_REQ_NONE              0x00000000UL
#define AMBOOT_BOOT_REQ_UPGRADE           0x5A5AA5A5UL
#define AMBOOT_BOOT_REQ_UPGRADE_INV       (AMBOOT_BOOT_REQ_UPGRADE ^ 0xFFFFFFFFUL)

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

/* Defined in boot/src/svc/amboot/boot_manager.c, placed in .bm. */
extern volatile BootManager_t g_bm;

void bm_write_pair(volatile uint32_t *field,
                         volatile uint32_t *inv,
                         uint32_t value);

bool bm_read_pair(const volatile uint32_t *field,
                        const volatile uint32_t *inv,
                        uint32_t *value);

bool bm_is_valid(void);
void bm_init(void);

#endif /* AMBOOT_BOOT_MANAGER_H */
