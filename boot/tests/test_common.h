/*
 * aboot - minimal host test helpers (no external framework).
 */
#ifndef ABOOT_TEST_COMMON_H
#define ABOOT_TEST_COMMON_H

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "aboot/aboot_config.h"
#if ABOOT_IS_PBL
#include "aboot/app_table.h"
#else
#include "aboot/boot_table.h"
#endif
#include "hal/hal_flash.h"
#include "pal/sim/sim_board.h"

#define TEST_CHECK(cond)                                                     \
    do {                                                                     \
        if (!(cond)) {                                                       \
            (void)fprintf(stderr, "FAIL %s:%d: %s\n",                        \
                          __FILE__, __LINE__, #cond);                        \
            return 1;                                                        \
        }                                                                    \
    } while (0)

#define TEST_MSG(fmt, ...)                                                   \
    (void)fprintf(stderr, "  " fmt "\n", ##__VA_ARGS__)

static inline void test_put_le32(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)(value & 0xFFU);
    p[1] = (uint8_t)((value >> 8U) & 0xFFU);
    p[2] = (uint8_t)((value >> 16U) & 0xFFU);
    p[3] = (uint8_t)((value >> 24U) & 0xFFU);
}

static inline uint32_t test_get_le32(const uint8_t *p)
{
    return ((uint32_t)p[0]) |
           ((uint32_t)p[1] << 8U) |
           ((uint32_t)p[2] << 16U) |
           ((uint32_t)p[3] << 24U);
}

static inline void test_put_be32(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)((value >> 24U) & 0xFFU);
    p[1] = (uint8_t)((value >> 16U) & 0xFFU);
    p[2] = (uint8_t)((value >> 8U) & 0xFFU);
    p[3] = (uint8_t)(value & 0xFFU);
}

typedef struct {
    uint32_t base_addr;
    uint32_t size;
    uint32_t valid_magic;
    uint32_t enabled;
} test_app_desc_t;

static inline bool test_get_app_desc(uint32_t index, test_app_desc_t *out)
{
    bool ok = false;

#if ABOOT_IS_PBL
    {
        const AppDescriptor_t *desc = app_table_get(index);

        if ((desc != 0) && (out != 0)) {
            out->base_addr = desc->base_addr;
            out->size = desc->size;
            out->valid_magic = desc->valid_magic;
            out->enabled = desc->enabled;
            ok = true;
        }
    }
#else
    {
        const BootTableEntry_t *desc = boot_table_get(index);

        if ((desc != 0) && (out != 0)) {
            out->base_addr = desc->base_addr;
            out->size = desc->size;
            out->valid_magic = desc->valid_magic;
            out->enabled = desc->enabled;
            ok = true;
        }
    }
#endif
    return ok;
}

static inline void test_install_app(uint32_t index)
{
    test_app_desc_t desc;
    uint8_t vectors[8];
    uint8_t magic[4];

    if (!test_get_app_desc(index, &desc)) {
        return;
    }

    test_put_le32(&vectors[0], 0x20008000UL);
    test_put_le32(&vectors[4], desc.base_addr + 0x101UL);
    sim_flash_set(desc.base_addr, vectors, sizeof(vectors));

    test_put_le32(magic, desc.valid_magic);
    sim_flash_set(desc.base_addr + desc.size - 4U, magic, sizeof(magic));
}

static inline void test_remove_app_signature(uint32_t index)
{
    test_app_desc_t desc;
    uint8_t erased[4] = { 0xFFU, 0xFFU, 0xFFU, 0xFFU };

    if (test_get_app_desc(index, &desc)) {
        sim_flash_set(desc.base_addr + desc.size - 4U,
                      erased, sizeof(erased));
    }
}

static inline bool test_app_signature_valid(uint32_t index)
{
    test_app_desc_t desc;
    uint8_t magic[4];
    bool ok = false;

    if (test_get_app_desc(index, &desc) &&
        (hal_flash_read(desc.base_addr + desc.size - 4U,
                        magic, sizeof(magic)) == 0)) {
        ok = (test_get_le32(magic) == desc.valid_magic);
    }
    return ok;
}

static inline bool test_app_vector_valid(uint32_t index)
{
    test_app_desc_t desc;
    uint8_t vectors[8];
    uint32_t msp;
    uint32_t pc;
    bool ok = false;

    if (test_get_app_desc(index, &desc) &&
        (hal_flash_read(desc.base_addr, vectors, sizeof(vectors)) == 0)) {
        msp = test_get_le32(&vectors[0]);
        pc = test_get_le32(&vectors[4]);
        ok = ((msp >= 4U) && ((msp & 7UL) == 0UL) &&
              ((pc & 1UL) != 0UL) &&
              (((pc & ~1UL) >= desc.base_addr) &&
               ((pc & ~1UL) < (desc.base_addr + desc.size))));
    }
    return ok;
}

#endif /* ABOOT_TEST_COMMON_H */
