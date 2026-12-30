/*
 * amboot (auto mcu bootloader) - range-checked flash operations.
 *
 * Policy:
 *   - The PBL region is never erased or programmed by this module.
 *   - The persistent sector is never erased or programmed by this module;
 *     boot_persist.c owns it.
 *   - Application slots are the only writable regions exposed here.
 */
#include "amboot/flash_engine.h"
#include "amboot/ambootcfg.h"
#include <stdbool.h>
#include "amboot/boot_table.h"
#include "amboot/sbl_api.h"
#include "hal/hal_flash.h"

#define FLASH_VERIFY_CHUNK  256U

static bool flash_range_in_flash(uint32_t addr, uint32_t len)
{
    const hal_flash_info_t *info = hal_flash_info();
    bool ok = false;

    if ((info != 0) && (len > 0U) && (addr >= info->base)) {
        uint32_t offset = addr - info->base;
        if ((offset < info->size) && (len <= (info->size - offset))) {
            ok = true;
        }
    }

    return ok;
}

static bool flash_range_is_writable(uint32_t addr, uint32_t len)
{
    uint32_t slot_index = 0U;

    if (!flash_range_in_flash(addr, len)) {
        return false;
    }

    if (len > (0xFFFFFFFFUL - addr)) {
        return false;
    }

    /* Only enabled boot-table segments are writable.  The PBL and the
     * persistent sector are deliberately outside this set. */
    return boot_table_find_by_address(addr, len, &slot_index);
}

int flash_engine_erase(uint32_t addr, uint32_t len)
{
    const hal_flash_info_t *info = hal_flash_info();
    uint32_t start;
    uint32_t end;
    uint32_t aligned_start;
    uint32_t aligned_end;
    int result = -1;

    if ((info == 0) || (info->sector_size == 0U) || (len == 0U)) {
        return -1;
    }

    if (len > (0xFFFFFFFFUL - addr)) {
        return -1;
    }

    start = addr;
    end = addr + len;
    aligned_start = start - (start % info->sector_size);
    if ((end % info->sector_size) != 0U) {
        aligned_end = end + (info->sector_size - (end % info->sector_size));
    } else {
        aligned_end = end;
    }

    if (aligned_end < end) {
        return -1;
    }

    if (flash_range_is_writable(aligned_start, aligned_end - aligned_start)) {
        hal_flash_prepare();
        result = hal_flash_erase(aligned_start, aligned_end - aligned_start);
    }

    return result;
}

int flash_engine_program(uint32_t addr, const uint8_t *data, uint32_t len)
{
    int result = -1;
    const uint32_t align = AMBOOT_FLASH_WRITE_ALIGN;
    uint32_t index;

    if ((data != 0) && (len > 0U) &&
        ((addr % align) == 0U) && ((len % align) == 0U) &&
        flash_range_in_flash(addr, len) &&
        boot_table_find_by_address(addr, len, &index)) {
        const BootTableEntry_t *desc = boot_table_get(index);
        if ((desc == 0) || (addr + len > desc->base_addr + desc->size - align)) {
            return -1;
        }
        hal_flash_prepare();
        result = hal_flash_program(addr, data, len);
    }

    return result;
}

int flash_engine_read(uint32_t addr, uint8_t *buf, uint32_t len)
{
    int result = -1;

    if ((buf != 0) && (len > 0U) && flash_range_in_flash(addr, len)) {
        result = hal_flash_read(addr, buf, len);
    }

    return result;
}

int flash_engine_verify(uint32_t addr, const uint8_t *data, uint32_t len)
{
    uint8_t buffer[FLASH_VERIFY_CHUNK];
    uint32_t offset = 0U;
    int result = 0;

    if ((data == 0) || (len == 0U)) {
        return -1;
    }

    while ((offset < len) && (result == 0)) {
        uint32_t chunk = len - offset;
        uint32_t i;

        if (chunk > FLASH_VERIFY_CHUNK) {
            chunk = FLASH_VERIFY_CHUNK;
        }

        if (flash_engine_read(addr + offset, buffer, chunk) != 0) {
            result = -1;
            break;
        }

        for (i = 0U; i < chunk; i++) {
            if (buffer[i] != data[offset + i]) {
                result = -2;
                break;
            }
        }

        offset += chunk;
    }

    return result;
}

int flash_engine_erase_app(uint32_t index)
{
    uint32_t step = 0U;
    int32_t status;
    do {
        status = flash_engine_erase_step(index, step++);
    } while (status == SBL_MORE);
    return status;
}

int32_t flash_engine_erase_step(uint32_t index, uint32_t step)
{
    const BootTableEntry_t *desc = boot_table_get(index);
    uint32_t sectors;
    if (desc == 0) {
        return SBL_ERR_RANGE;
    }
    sectors = desc->size / AMBOOT_FLASH_SECTOR_SIZE;
    if (step >= sectors) {
        return SBL_ERR_RANGE;
    }
    /* Invalidate first. Return to PBL only between completed FTFC jobs. */
    if (flash_engine_erase(desc->base_addr + (sectors - step - 1U) * AMBOOT_FLASH_SECTOR_SIZE,
                           AMBOOT_FLASH_SECTOR_SIZE) != 0) {
        return SBL_ERR_FLASH;
    }
    return (step + 1U == sectors) ? SBL_OK : SBL_MORE;
}

int flash_engine_mark_app_valid(uint32_t index)
{
    const BootTableEntry_t *desc = boot_table_get(index);
    uint32_t phrase[2];
    int result = -1;

    if ((desc != 0) && (desc->size >= 8U)) {
        uint32_t address = desc->base_addr + desc->size - 8U;

        /* Write an aligned phrase: padding word then the valid magic at
         * slot_end - 4. */
        phrase[0] = 0xFFFFFFFFUL;
        phrase[1] = AMBOOT_APP_VALID_MAGIC;
        if (flash_range_is_writable(address, sizeof(phrase))) {
            hal_flash_prepare();
            if (hal_flash_program(address, (const uint8_t *)phrase, sizeof(phrase)) == 0) {
                result = flash_engine_verify(address, (const uint8_t *)phrase, sizeof(phrase));
            }
        }
    }

    return result;
}
