/*
 * amboot (auto mcu bootloader) - SBL function table (PBL <-> RAM SBL interface, architecture §9.2).
 *
 * The SBL image starts with this table.  The PBL validates the header and the
 * function words as raw 32-bit words (see pbl/core/sbl_loader.c), so the layout
 * below is the wire contract and must not change without bumping the version.
 */
#ifndef AMBOOT_SBL_API_H
#define AMBOOT_SBL_API_H

#include <stdint.h>

#define AMBOOT_SBL_API_MAGIC       0x53424C31UL /* 'SBL1' */
#define AMBOOT_SBL_API_VERSION     2U

/* Number of boot-table entries owned by the SBL (src/svc/boot_table.c). */
#define AMBOOT_BOOT_TABLE_MAX_ENTRIES 8U

/* Four header words followed by eight Cortex-M function pointers. */
#define AMBOOT_SBL_API_WORDS       12U
#define SBL_API_IDX_CRC           3U

/* Word indices inside the table. */
#define SBL_API_IDX_INIT          4U
#define SBL_API_IDX_PERSIST_SAVE  9U
#define SBL_API_IDX_PERSIST_ERASE 10U

/* Return codes. */
#define SBL_OK                    0
#define SBL_MORE                  1
#define SBL_ERR_RANGE             (-1)
#define SBL_ERR_ALIGN             (-2)
#define SBL_ERR_PROTECTED         (-3)
#define SBL_ERR_FLASH             (-4)
#define SBL_ERR_VERIFY            (-5)

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t image_size;
    uint32_t image_crc; /* IEEE CRC32 over image with this word zeroed */
    int32_t (*init)(void);                                          /* clear .bss, init flash driver */
    int32_t (*erase_segment)(uint32_t seg_index, uint32_t step); /* from last sector, SBL_MORE until done */
    int32_t (*program_phrase)(uint32_t addr, const uint8_t *data8); /* 8-byte phrase program */
    int32_t (*table_query)(uint32_t addr, uint32_t len);            /* segment index or error */
    int32_t (*mark_app_valid)(uint32_t seg_index);                  /* write AMBOOT_APP_VALID_MAGIC */
    int32_t (*persist_save)(uint32_t active, uint32_t attempts);
    int32_t (*persist_erase)(void);                                 /* NULL when persistence is off */
    int32_t (*write_fingerprint)(const uint8_t *data);
} sbl_api_t;

extern const sbl_api_t g_sbl_api;

#endif /* AMBOOT_SBL_API_H */
