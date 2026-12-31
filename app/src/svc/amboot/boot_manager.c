/*
 * amboot (auto mcu bootloader) - BootManager shared area.
 *
 * Write order is inverse first, then value.  A reader that observes a torn
 * write sees a value/inverse mismatch and rejects the field.
 */
#include "amboot/boot_manager.h"
#include "amboot/compiler.h"

#define BM_RESERVED_WORDS  6U

volatile BootManager_t g_bm AMBOOT_SECTION(".bm") AMBOOT_USED;

static bool bm_field_valid(uint32_t value, uint32_t inverse)
{
    return ((value ^ inverse) == 0xFFFFFFFFUL);
}

void bm_write_pair(volatile uint32_t *field,
                   volatile uint32_t *inv,
                   uint32_t value)
{
    if ((field != 0) && (inv != 0)) {
        *inv = ~value;
        *field = value;
    }
}

bool bm_read_pair(const volatile uint32_t *field,
                  const volatile uint32_t *inv,
                  uint32_t *value)
{
    bool ok = false;
    uint32_t first;
    uint32_t second;

    if ((field != 0) && (inv != 0) && (value != 0)) {
        first = *field;
        second = *inv;
        if (bm_field_valid(first, second)) {
            *value = first;
            ok = true;
        }
    }

    return ok;
}

bool bm_is_valid(void)
{
    uint32_t magic = 0U;
    bool ok;

    ok = bm_read_pair(&g_bm.struct_magic,
                      &g_bm.struct_magic_inv,
                      &magic);
    return (ok && (magic == AMBOOT_BM_STRUCT_MAGIC));
}

void bm_init(void)
{
    uint32_t i;

    bm_write_pair(&g_bm.upgrade_request,
                  &g_bm.upgrade_request_inv,
                  AMBOOT_BOOT_REQ_NONE);
    bm_write_pair(&g_bm.active_app_index,
                  &g_bm.active_app_index_inv,
                  AMBOOT_BM_INVALID_APP);
    bm_write_pair(&g_bm.attempt_count,
                  &g_bm.attempt_count_inv,
                  0U);
    bm_write_pair(&g_bm.reset_response,
                  &g_bm.reset_response_inv,
                  0U);

    for (i = 0U; i < BM_RESERVED_WORDS; i++) {
        g_bm.reserved[i] = 0U;
    }

    /* Publish the structure last. */
    bm_write_pair(&g_bm.struct_magic,
                  &g_bm.struct_magic_inv,
                  AMBOOT_BM_STRUCT_MAGIC);
}
