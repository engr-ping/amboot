/*
 * amboot (auto mcu bootloader) - RAM SBL function table implementation.
 *
 * The SBL is a flash driver package, not a program: no vector table, no reset
 * handler and no main().  The PBL writes the image into SRAM_L, validates the
 * table at the image start and calls the entries.  The table lives in
 * .sbl_api, which the linker script places first.
 */
#include "amboot/sbl_api.h"
#include "amboot/ambootcfg.h"
#include "amboot/boot_persist.h"
#include "amboot/compiler.h"
#include "amboot/boot_table.h"
#include "amboot/flash_engine.h"
#include "hal/hal_flash.h"

#if defined(AMBOOT_PLATFORM_S32K144)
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
#endif

/* Called by the PBL once per flash session, after validation.  .data is
 * already in place (flat image), .bss is cleared here. */
static int32_t sbl_init(void)
{
#if defined(AMBOOT_PLATFORM_S32K144)
    sbl_clear_bss();
#endif
    return ((hal_flash_init() == 0) && boot_table_is_valid()) ? SBL_OK : SBL_ERR_FLASH;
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
    if ((desc == 0) || (addr != desc->base_addr) ||
        (len > desc->size - AMBOOT_FLASH_WRITE_ALIGN)) {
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

static int32_t sbl_write_fingerprint(const uint8_t *data)
{
    uint8_t image[AMBOOT_FINGERPRINT_STORAGE_SIZE];
    uint32_t i;

    if (data == 0) {
        return SBL_ERR_RANGE;
    }
    for (i = 0U; i < sizeof(image); i++) {
        image[i] = (i < AMBOOT_FINGERPRINT_SIZE) ? data[i] : 0xFFU;
    }
    hal_flash_prepare();
    if ((hal_flash_erase(AMBOOT_FINGERPRINT_ADDR, AMBOOT_FLASH_SECTOR_SIZE) != 0) ||
        (hal_flash_program(AMBOOT_FINGERPRINT_ADDR, image, sizeof(image)) != 0)) {
        return SBL_ERR_FLASH;
    }
    return (flash_engine_verify(AMBOOT_FINGERPRINT_ADDR, image, sizeof(image)) == 0)
           ? SBL_OK : SBL_ERR_VERIFY;
}

#if AMBOOT_PERSIST_ENABLED
static int32_t sbl_persist_save(uint32_t active, uint32_t attempts)
{
    return boot_persist_save(active, attempts) ? SBL_OK : SBL_ERR_FLASH;
}

static int32_t sbl_persist_erase(void)
{
    return boot_persist_erase() ? SBL_OK : SBL_ERR_FLASH;
}
#endif

const sbl_api_t g_sbl_api AMBOOT_SECTION(".sbl_api") AMBOOT_USED = {
    AMBOOT_SBL_API_MAGIC,
    AMBOOT_SBL_API_VERSION,
#if defined(AMBOOT_PLATFORM_S32K144)
    (uint32_t)(uintptr_t)_sbl_image_size,
#else
    0U,
#endif
    0U,
    sbl_init,
    flash_engine_erase_step,
    sbl_program_phrase,
    sbl_table_query,
    sbl_mark_app_valid,
#if AMBOOT_PERSIST_ENABLED
    sbl_persist_save,
    sbl_persist_erase,
#else
    0,
    0,
#endif
    sbl_write_fingerprint
};
