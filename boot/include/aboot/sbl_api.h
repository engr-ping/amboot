/*
 * aboot - SBL function table (PBL <-> RAM SBL interface, architecture §9.2).
 *
 * The SBL image starts with this table.  The PBL validates the header and the
 * function words as raw 32-bit words (see core/sbl_loader.c), so the layout
 * below is the wire contract and must not change without bumping the version.
 */
#ifndef ABOOT_SBL_API_H
#define ABOOT_SBL_API_H

#include <stdint.h>

#define ABOOT_SBL_API_MAGIC       0x53424C31UL /* 'SBL1' */
#define ABOOT_SBL_API_VERSION     1U

/* 4 header words followed by 7 function words. */
#define ABOOT_SBL_API_WORDS       11U

/* Word indices inside the table. */
#define SBL_API_IDX_INIT          4U
#define SBL_API_IDX_PERSIST_SAVE  9U
#define SBL_API_IDX_PERSIST_ERASE 10U

/* Return codes. */
#define SBL_OK                    0
#define SBL_ERR_RANGE             (-1)
#define SBL_ERR_ALIGN             (-2)
#define SBL_ERR_PROTECTED         (-3)
#define SBL_ERR_FLASH             (-4)
#define SBL_ERR_VERIFY            (-5)

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t image_size;
    uint32_t reserved;
    int32_t (*init)(void);                                          /* clear .bss, init flash driver */
    int32_t (*erase_segment)(uint32_t seg_index);                   /* BootTable segment erase */
    int32_t (*program_phrase)(uint32_t addr, const uint8_t *data8); /* 8-byte phrase program */
    int32_t (*table_query)(uint32_t addr, uint32_t len);            /* segment index or error */
    int32_t (*mark_app_valid)(uint32_t seg_index);                  /* write ABOOT_APP_VALID_MAGIC */
    int32_t (*persist_save)(void);                                  /* NULL when persistence is off */
    int32_t (*persist_erase)(void);                                 /* NULL when persistence is off */
} sbl_api_t;

#endif /* ABOOT_SBL_API_H */
