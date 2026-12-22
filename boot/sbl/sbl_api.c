/*
 * aboot - RAM SBL function table implementation.
 *
 * The SBL is a flash driver package, not a program: no vector table, no reset
 * handler and no main().  The PBL writes the image into SRAM_L, validates the
 * table at the image start and calls the entries.  The table lives in
 * .sbl_api, which the linker script places first.
 */
#include "aboot/sbl_api.h"
#include "aboot/compiler.h"
#include "aboot/boot_table.h"
#include "aboot/flash_engine.h"
#include "hal/hal_flash.h"

/* Linker symbols (s32k144_sbl.ld). */
extern uint32_t _sbss[];
extern uint32_t _ebss[];
extern const uint8_t _sbl_image_size[]; /* absolute value: image length */

static void sbl_clear_bss(void)
{
    volatile uint32_t *p = (volatile uint32_t *)(uintptr_t)_sbss;
    volatile uint32_t *end = (volatile uint32_t *)(uintptr_t)_ebss;

    while (p < end) {
        *p = 0U;
        p++;
    }
}

/* Called by the PBL once per flash session, after validation.  .data is
 * already in place (flat image), .bss is cleared here. */
static int32_t sbl_init(void)
{
    sbl_clear_bss();
    return (hal_flash_init() == 0) ? SBL_OK : SBL_ERR_FLASH;
}

static int32_t sbl_erase_segment(uint32_t seg_index)
{
    if (boot_table_get(seg_index) == 0) {
        return SBL_ERR_RANGE;
    }
    return (flash_engine_erase_app(seg_index) == 0) ? SBL_OK : SBL_ERR_FLASH;
}

static int32_t sbl_program_phrase(uint32_t addr, const uint8_t *data8)
{
    if (data8 == 0) {
        return SBL_ERR_RANGE;
    }
    if ((addr & 7U) != 0U) {
        return SBL_ERR_ALIGN;
    }
    return (flash_engine_program(addr, data8, 8U) == 0) ? SBL_OK : SBL_ERR_FLASH;
}

/* Only a segment's start address is accepted: the PBL writes whole segments
 * and the SBL is the authority for segment boundaries. */
static int32_t sbl_table_query(uint32_t addr, uint32_t len)
{
    uint32_t index = 0U;
    const BootTableEntry_t *desc;

    if (!boot_table_find_by_address(addr, len, &index)) {
        return SBL_ERR_RANGE;
    }
    desc = boot_table_get(index);
    if ((desc == 0) || (addr != desc->base_addr)) {
        return SBL_ERR_RANGE;
    }
    return (int32_t)index;
}

static int32_t sbl_mark_app_valid(uint32_t seg_index)
{
    if (boot_table_get(seg_index) == 0) {
        return SBL_ERR_RANGE;
    }
    return (flash_engine_mark_app_valid(seg_index) == 0) ? SBL_OK : SBL_ERR_FLASH;
}

/* Persistence is not wired in this image yet: the entries are NULL and the
 * PBL accepts NULL for them. */
const sbl_api_t g_sbl_api ABOOT_SECTION(".sbl_api") ABOOT_USED = {
    ABOOT_SBL_API_MAGIC,
    ABOOT_SBL_API_VERSION,
    (uint32_t)(uintptr_t)_sbl_image_size,
    0U,
    sbl_init,
    sbl_erase_segment,
    sbl_program_phrase,
    sbl_table_query,
    sbl_mark_app_valid,
    0,
    0
};
