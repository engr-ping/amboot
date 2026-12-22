/*
 * aboot - flash programming service.
 */
#include "protocol/flash_service.h"
#include "aboot/aboot_config.h"
#include "aboot/boot_table.h"
#include "aboot/boot_manager.h"
#include "aboot/crc32.h"
#include "aboot/flash_engine.h"
#include "aboot/sbl_loader.h"

typedef enum {
    DOWNLOAD_STATE_IDLE = 0,
    DOWNLOAD_STATE_ACTIVE,
    DOWNLOAD_STATE_COMPLETE
} download_state_t;

typedef struct {
    uint8_t state;
    bool target_is_sbl_ram;
    uint32_t app_index;
    uint32_t addr;
    uint32_t len;
    uint32_t received;
    uint32_t written;
    uint32_t crc;
    uint32_t final_crc;
    uint8_t stash[ABOOT_FLASH_WRITE_ALIGN];
    uint32_t stash_len;
    uint8_t expected_bsc;
} download_context_t;

static download_context_t s_dl;

static uint32_t read_be32(const uint8_t *data)
{
    return ((uint32_t)data[0] << 24U) |
           ((uint32_t)data[1] << 16U) |
           ((uint32_t)data[2] << 8U) |
           (uint32_t)data[3];
}

static void download_clear(void)
{
    uint32_t i;

    s_dl.state = (uint8_t)DOWNLOAD_STATE_IDLE;
    s_dl.target_is_sbl_ram = false;
    s_dl.app_index = 0U;
    s_dl.addr = 0U;
    s_dl.len = 0U;
    s_dl.received = 0U;
    s_dl.written = 0U;
    s_dl.crc = ABOOT_CRC32_INIT;
    s_dl.final_crc = 0U;
    s_dl.stash_len = 0U;
    s_dl.expected_bsc = 1U;
    for (i = 0U; i < ABOOT_FLASH_WRITE_ALIGN; i++) {
        s_dl.stash[i] = 0U;
    }
}

/* Programs one 8-byte phrase.  PBL: through the SBL function table; SBL:
 * direct flash engine call. */
static int dl_program_phrase(uint32_t addr, const uint8_t *data)
{
#if ABOOT_IS_PBL
    const sbl_api_t *api = sbl_loader_api();

    return ((api != 0) && (api->program_phrase(addr, data) == SBL_OK)) ? 0 : -1;
#else
    return flash_engine_program(addr, data, ABOOT_FLASH_WRITE_ALIGN);
#endif
}

void flash_service_init(void)
{
    download_clear();
#if ABOOT_IS_PBL
    sbl_loader_abort();
#endif
}

void flash_service_abort(void)
{
#if ABOOT_IS_PBL
    if (s_dl.target_is_sbl_ram || (s_dl.state == (uint8_t)DOWNLOAD_STATE_ACTIVE)) {
        sbl_loader_abort();
    }
#endif
    download_clear();
}

bool flash_service_download_active(void)
{
    return (s_dl.state == (uint8_t)DOWNLOAD_STATE_ACTIVE);
}

uint32_t flash_service_get_expected_bsc(void)
{
    return (uint32_t)s_dl.expected_bsc;
}

uint32_t flash_service_get_received(void)
{
    return s_dl.received;
}

flash_service_result_t flash_service_check_download(uint32_t addr,
                                                    uint32_t len,
                                                    uint32_t *slot_index)
{
    flash_service_result_t result = FLASH_SERVICE_ERR_RANGE;

    if (len == 0U) {
        return FLASH_SERVICE_ERR_PARAM;
    }

#if ABOOT_IS_PBL
    if (addr == ABOOT_SBL_BASE) {
        if ((len >= 8U) && (len <= ABOOT_SBL_SIZE)) {
            result = FLASH_SERVICE_OK;
        }
    } else {
        /* Application segment: the SBL table decides the segment. */
        const sbl_api_t *api = sbl_loader_api();
        int32_t seg;

        if (api != 0) {
            seg = api->table_query(addr, len);
            if (seg >= 0) {
                if (slot_index != 0) {
                    *slot_index = (uint32_t)seg;
                }
                result = FLASH_SERVICE_OK;
            }
        }
    }
#else
    {
        uint32_t index = 0U;
        const BootTableEntry_t *desc;

        if (!boot_table_find_by_address(addr, len, &index)) {
            return FLASH_SERVICE_ERR_RANGE;
        }

        desc = boot_table_get(index);
        if ((desc == 0) || (desc->enabled == 0U) || (addr != desc->base_addr)) {
            return FLASH_SERVICE_ERR_RANGE;
        }

        if (slot_index != 0) {
            *slot_index = index;
        }
        result = FLASH_SERVICE_OK;
    }
#endif

    return result;
}

flash_service_result_t flash_service_begin_download(uint32_t addr,
                                                    uint32_t len,
                                                    bool erase)
{
    uint32_t slot_index = 0U;
    flash_service_result_t result;

    result = flash_service_check_download(addr, len, &slot_index);
    if (result != FLASH_SERVICE_OK) {
        return result;
    }

    download_clear();
    s_dl.target_is_sbl_ram = ((ABOOT_IS_PBL != 0) && (addr == ABOOT_SBL_BASE));
    s_dl.addr = addr;
    s_dl.len = len;
    s_dl.app_index = slot_index;

#if ABOOT_IS_PBL
    if (s_dl.target_is_sbl_ram) {
        if (sbl_loader_begin(len) != 0) {
            download_clear();
            return FLASH_SERVICE_ERR_PARAM;
        }
    } else if (erase) {
        const sbl_api_t *api = sbl_loader_api();

        if ((api == 0) || (api->erase_segment(slot_index) != SBL_OK)) {
            download_clear();
            return FLASH_SERVICE_ERR_FLASH;
        }
    } else {
        /* No erase requested: the segment is programmed as is. */
    }
#else
    if (erase) {
        if (flash_engine_erase_app(slot_index) != 0) {
            download_clear();
            return FLASH_SERVICE_ERR_FLASH;
        }
    }
#endif

    s_dl.state = (uint8_t)DOWNLOAD_STATE_ACTIVE;
    s_dl.expected_bsc = 1U;
    s_dl.crc = ABOOT_CRC32_INIT;
    return FLASH_SERVICE_OK;
}

flash_service_result_t flash_service_transfer(uint8_t bsc,
                                              const uint8_t *data,
                                              uint32_t len)
{
    flash_service_result_t result = FLASH_SERVICE_OK;

    if (s_dl.state != (uint8_t)DOWNLOAD_STATE_ACTIVE) {
        return FLASH_SERVICE_ERR_SEQUENCE;
    }

    if (bsc != s_dl.expected_bsc) {
        return FLASH_SERVICE_ERR_BSC;
    }

    if ((data == 0) || (len == 0U)) {
        return FLASH_SERVICE_ERR_PARAM;
    }

    if (len > (s_dl.len - s_dl.received)) {
        return FLASH_SERVICE_ERR_RANGE;
    }

#if ABOOT_IS_PBL
    if (s_dl.target_is_sbl_ram) {
        if (sbl_loader_write(s_dl.received, data, len) != 0) {
            s_dl.state = (uint8_t)DOWNLOAD_STATE_IDLE;
            return FLASH_SERVICE_ERR_FLASH;
        }
    } else
#endif
    {
        uint32_t pos = 0U;

        while ((pos < len) && (result == FLASH_SERVICE_OK)) {
            uint32_t space = ABOOT_FLASH_WRITE_ALIGN - s_dl.stash_len;
            uint32_t chunk = len - pos;
            uint32_t i;

            if (chunk > space) {
                chunk = space;
            }

            for (i = 0U; i < chunk; i++) {
                s_dl.stash[s_dl.stash_len + i] = data[pos + i];
            }
            s_dl.stash_len += chunk;
            pos += chunk;

            if (s_dl.stash_len == ABOOT_FLASH_WRITE_ALIGN) {
                if (dl_program_phrase(s_dl.addr + s_dl.written, s_dl.stash) != 0) {
                    result = FLASH_SERVICE_ERR_FLASH;
                    s_dl.state = (uint8_t)DOWNLOAD_STATE_IDLE;
                } else {
                    s_dl.written += ABOOT_FLASH_WRITE_ALIGN;
                    s_dl.stash_len = 0U;
                }
            }
        }
    }

    if (result == FLASH_SERVICE_OK) {
        s_dl.crc = crc32_update(s_dl.crc, data, len);
        s_dl.received += len;
        s_dl.expected_bsc = (uint8_t)((bsc + 1U) & 0xFFU);
    }

    return result;
}

flash_service_result_t flash_service_transfer_exit(const uint8_t *crc,
                                                   uint32_t crc_len,
                                                   uint32_t *crc_out)
{
    uint32_t final_crc;
    flash_service_result_t result = FLASH_SERVICE_OK;

    if ((s_dl.state != (uint8_t)DOWNLOAD_STATE_ACTIVE) ||
        (s_dl.received != s_dl.len)) {
        return FLASH_SERVICE_ERR_SEQUENCE;
    }

    if ((crc_len != 0U) && (crc_len != 4U)) {
        return FLASH_SERVICE_ERR_PARAM;
    }

    if ((crc == 0) && (crc_len != 0U)) {
        return FLASH_SERVICE_ERR_PARAM;
    }

    final_crc = crc32_final(s_dl.crc);

    if (crc_len == 4U) {
        if (read_be32(crc) != final_crc) {
            return FLASH_SERVICE_ERR_CRC;
        }
    } else if ((crc_len == 0U) && (ABOOT_REQUIRE_DOWNLOAD_CRC != 0)) {
        return FLASH_SERVICE_ERR_PARAM;
    } else {
        /* No CRC supplied and it is optional. */
    }

#if ABOOT_IS_PBL
    if (s_dl.target_is_sbl_ram) {
        if (sbl_loader_validate(final_crc, true) != 0) {
            s_dl.state = (uint8_t)DOWNLOAD_STATE_IDLE;
            return FLASH_SERVICE_ERR_FLASH;
        }
    } else
#endif
    if (s_dl.stash_len > 0U) {
        uint8_t tail[ABOOT_FLASH_WRITE_ALIGN];
        uint32_t i;

        for (i = 0U; i < ABOOT_FLASH_WRITE_ALIGN; i++) {
            tail[i] = (i < s_dl.stash_len) ? s_dl.stash[i] : 0xFFU;
        }

        if (dl_program_phrase(s_dl.addr + s_dl.written, tail) != 0) {
            s_dl.state = (uint8_t)DOWNLOAD_STATE_IDLE;
            return FLASH_SERVICE_ERR_FLASH;
        }
        s_dl.written += ABOOT_FLASH_WRITE_ALIGN;
        s_dl.stash_len = 0U;
    }

    if (result == FLASH_SERVICE_OK) {
        s_dl.final_crc = final_crc;
        s_dl.state = (uint8_t)DOWNLOAD_STATE_COMPLETE;
        if (crc_out != 0) {
            *crc_out = final_crc;
        }
    }

    return result;
}

flash_service_result_t flash_service_finalize(const uint8_t *crc,
                                              uint32_t crc_len)
{
    flash_service_result_t result = FLASH_SERVICE_OK;

    if (s_dl.state != (uint8_t)DOWNLOAD_STATE_COMPLETE) {
        return FLASH_SERVICE_ERR_SEQUENCE;
    }

    if ((crc_len != 0U) && (crc_len != 4U)) {
        return FLASH_SERVICE_ERR_PARAM;
    }

    if ((crc == 0) && (crc_len != 0U)) {
        return FLASH_SERVICE_ERR_PARAM;
    }

    if ((crc_len == 4U) && (read_be32(crc) != s_dl.final_crc)) {
        return FLASH_SERVICE_ERR_CRC;
    }

#if ABOOT_IS_PBL
    if (s_dl.target_is_sbl_ram) {
        if (sbl_loader_validate(s_dl.final_crc, true) != 0) {
            return FLASH_SERVICE_ERR_FLASH;
        }
    } else {
        const sbl_api_t *api = sbl_loader_api();

        if ((api == 0) || (api->mark_app_valid(s_dl.app_index) != SBL_OK)) {
            return FLASH_SERVICE_ERR_FLASH;
        }
        boot_mgr_clear_upgrade_request();
        boot_mgr_reset_attempts();
        s_dl.state = (uint8_t)DOWNLOAD_STATE_IDLE;
    }
#else
    {
        uint32_t flash_crc = 0U;

        if (flash_engine_crc(s_dl.addr, s_dl.len, &flash_crc) != 0) {
            return FLASH_SERVICE_ERR_FLASH;
        }
        if (flash_crc != s_dl.final_crc) {
            return FLASH_SERVICE_ERR_CRC;
        }
        if (flash_engine_mark_app_valid(s_dl.app_index) != 0) {
            return FLASH_SERVICE_ERR_FLASH;
        }

        boot_mgr_clear_upgrade_request();
        boot_mgr_reset_attempts();
        s_dl.state = (uint8_t)DOWNLOAD_STATE_IDLE;
    }
#endif

    return result;
}

flash_service_result_t flash_service_erase(const uint8_t *params,
                                           uint32_t params_len)
{
    flash_service_result_t result = FLASH_SERVICE_OK;

    if ((params == 0) && (params_len != 0U)) {
        return FLASH_SERVICE_ERR_PARAM;
    }
    if (params_len > 1U) {
        return FLASH_SERVICE_ERR_PARAM;
    }

    flash_service_abort();

#if ABOOT_IS_PBL
    {
        const sbl_api_t *api = sbl_loader_api();
        bool erased_any = false;

        if (api == 0) {
            return FLASH_SERVICE_ERR_SEQUENCE;
        }
        if (params_len == 1U) {
            int32_t sbl_result = api->erase_segment((uint32_t)params[0]);

            if (sbl_result == SBL_ERR_RANGE) {
                return FLASH_SERVICE_ERR_PARAM;
            }
            if (sbl_result != SBL_OK) {
                return FLASH_SERVICE_ERR_FLASH;
            }
        } else {
            uint32_t i;

            for (i = 0U; i < ABOOT_BOOT_TABLE_MAX_ENTRIES; i++) {
                int32_t sbl_result = api->erase_segment(i);

                if (sbl_result == SBL_ERR_RANGE) {
                    continue;
                }
                if (sbl_result != SBL_OK) {
                    return FLASH_SERVICE_ERR_FLASH;
                }
                erased_any = true;
            }
            if (!erased_any) {
                return FLASH_SERVICE_ERR_PARAM;
            }
        }
    }
#else
    if (params_len == 1U) {
        uint32_t index = (uint32_t)params[0];
        const BootTableEntry_t *desc = boot_table_get(index);

        if ((desc == 0) || (desc->enabled == 0U)) {
            return FLASH_SERVICE_ERR_PARAM;
        }
        if (flash_engine_erase_app(index) != 0) {
            return FLASH_SERVICE_ERR_FLASH;
        }
    } else {
        uint32_t i;

        for (i = 0U; i < boot_table_count(); i++) {
            const BootTableEntry_t *desc = boot_table_get(i);

            if ((desc != 0) && (desc->enabled != 0U)) {
                if (flash_engine_erase_app(i) != 0) {
                    return FLASH_SERVICE_ERR_FLASH;
                }
            }
        }
    }
#endif

    return result;
}
