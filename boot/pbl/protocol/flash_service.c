/* PBL owns the transaction. Only the validated RAM SBL may modify Flash. */
#include "pbl/protocol/flash_service.h"
#include "amboot/ambootcfg.h"
#include "amboot/app_table.h"
#include "amboot/boot_manager.h"
#include "amboot/crc32.h"
#include "amboot/sbl_loader.h"
#include "hal/hal_flash.h"

typedef enum {
    IDLE, RECEIVING_SBL, SBL_COMPLETE, SBL_LOADED, FINGERPRINT_WRITTEN,
    APP_ERASED, RECEIVING_APP, APP_COMPLETE, APP_CRC_OK, APP_COMMITTED
} flash_state_t;

static flash_state_t s_state;
static uint8_t s_fingerprint[AMBOOT_FINGERPRINT_SIZE];
static uint32_t s_index;
static struct {
    uint32_t addr;
    uint32_t len;
    uint32_t received;
    uint32_t crc;
    uint8_t stash[AMBOOT_FLASH_WRITE_ALIGN];
    uint8_t expected_bsc;
} s_dl;

static void clear_download(void)
{
    uint32_t i;
    s_dl.addr = 0U;
    s_dl.len = 0U;
    s_dl.received = 0U;
    s_dl.expected_bsc = 1U;
    s_dl.crc = AMBOOT_CRC32_INIT;
    for (i = 0U; i < sizeof(s_dl.stash); i++) {
        s_dl.stash[i] = 0xFFU;
    }
}

void flash_service_init(void)
{
    clear_download();
    sbl_loader_abort();
    s_state = IDLE;
}

void flash_service_abort(void)
{
    /* Before F107, retry from SBL download. Afterwards require a fresh erase. */
    if (s_state < FINGERPRINT_WRITTEN) {
        flash_service_init();
    } else if (s_state != APP_COMMITTED) {
        clear_download();
        s_state = FINGERPRINT_WRITTEN;
    }
}

bool flash_service_download_active(void)
{
    return (s_state == RECEIVING_SBL) || (s_state == RECEIVING_APP);
}

bool flash_service_committed(void)
{
    return s_state == APP_COMMITTED;
}

static bool app_range_matches(uint32_t index, uint32_t addr, uint32_t len)
{
    const AppDescriptor_t *desc = app_table_get(index);
    const sbl_api_t *api = sbl_loader_api();

    return (desc != 0) && (desc->enabled != 0U) && (addr == desc->base_addr) &&
           (len > 0U) && (len <= desc->size - AMBOOT_FLASH_WRITE_ALIGN) &&
           (api != 0) && (api->table_query(addr, len) == (int32_t)index);
}

static flash_service_result_t check_blank(uint32_t addr, uint32_t len, int (*progress)(void))
{
    uint8_t data[256];
    while (len != 0U) {
        uint32_t n = (len < sizeof(data)) ? len : sizeof(data);
        uint32_t i;
        if ((progress() != 0) || (hal_flash_read(addr, data, n) != 0)) {
            return FLASH_SERVICE_ERR_FLASH;
        }
        for (i = 0U; i < n; i++) {
            if (data[i] != 0xFFU) {
                return FLASH_SERVICE_ERR_CONDITION;
            }
        }
        addr += n;
        len -= n;
    }
    return FLASH_SERVICE_OK;
}

flash_service_result_t flash_service_begin_download(uint32_t addr, uint32_t len, int (*progress)(void))
{
    if (addr == AMBOOT_SBL_BASE) {
        if ((len < 8U) || (len > AMBOOT_SBL_SIZE)) {
            return FLASH_SERVICE_ERR_RANGE;
        }
        if (s_state != IDLE) {
            return FLASH_SERVICE_ERR_SEQUENCE;
        }
        if (sbl_loader_begin(len) != 0) {
            return FLASH_SERVICE_ERR_FLASH;
        }
        s_state = RECEIVING_SBL;
    } else {
        uint32_t index;
        const AppDescriptor_t *desc;
        if (!app_find_by_address(addr, len, &index)) {
            return FLASH_SERVICE_ERR_RANGE;
        }
        desc = app_table_get(index);
        if ((addr != desc->base_addr) || (len > desc->size - AMBOOT_FLASH_WRITE_ALIGN)) {
            return FLASH_SERVICE_ERR_RANGE;
        }
        if ((s_state != APP_ERASED) || (index != s_index)) {
            return FLASH_SERVICE_ERR_SEQUENCE;
        }
        if (!app_range_matches(index, addr, len)) {
            return FLASH_SERVICE_ERR_RANGE;
        }
        flash_service_result_t result = check_blank(addr, desc->size, progress);
        if (result != FLASH_SERVICE_OK) {
            return result;
        }
        s_state = RECEIVING_APP;
    }
    clear_download();
    s_dl.addr = addr;
    s_dl.len = len;
    return FLASH_SERVICE_OK;
}

static bool program_stash(void)
{
    const sbl_api_t *api = sbl_loader_api();
    uint32_t offset = (s_dl.received - 1U) & ~(AMBOOT_FLASH_WRITE_ALIGN - 1U);
    uint32_t i;
    if ((api == 0) || (api->program_phrase(s_dl.addr + offset, s_dl.stash) != SBL_OK)) {
        return false;
    }
    for (i = 0U; i < sizeof(s_dl.stash); i++) {
        s_dl.stash[i] = 0xFFU;
    }
    return true;
}

flash_service_result_t flash_service_transfer(uint8_t bsc, const uint8_t *data, uint32_t len)
{
    if (!flash_service_download_active()) {
        return FLASH_SERVICE_ERR_SEQUENCE;
    }
    if (bsc != s_dl.expected_bsc) {
        return FLASH_SERVICE_ERR_BSC;
    }
    if ((data == 0) || (len == 0U) || (len > AMBOOT_UDS_MAX_BLOCK_LENGTH)) {
        return FLASH_SERVICE_ERR_PARAM;
    }
    if (len > s_dl.len - s_dl.received) {
        return FLASH_SERVICE_ERR_SIZE;
    }
    if (s_state == RECEIVING_SBL) {
        if (sbl_loader_write(s_dl.received, data, len) != 0) {
            return FLASH_SERVICE_ERR_FLASH;
        }
        s_dl.received += len;
    } else {
        uint32_t i;
        for (i = 0U; i < len; i++) {
            s_dl.stash[s_dl.received % AMBOOT_FLASH_WRITE_ALIGN] = data[i];
            s_dl.received++;
            if (((s_dl.received % AMBOOT_FLASH_WRITE_ALIGN) == 0U) && !program_stash()) {
                return FLASH_SERVICE_ERR_FLASH;
            }
        }
    }
    s_dl.crc = crc32_update(s_dl.crc, data, len);
    s_dl.expected_bsc++;
    return FLASH_SERVICE_OK;
}

flash_service_result_t flash_service_transfer_exit(void)
{
    if (!flash_service_download_active()) {
        return FLASH_SERVICE_ERR_SEQUENCE;
    }
    if (s_dl.received != s_dl.len) {
        return FLASH_SERVICE_ERR_PARAM;
    }
    if (s_state == RECEIVING_SBL) {
        s_state = SBL_COMPLETE;
    } else {
        if (((s_dl.received % AMBOOT_FLASH_WRITE_ALIGN) != 0U) && !program_stash()) {
            return FLASH_SERVICE_ERR_FLASH;
        }
        s_state = APP_COMPLETE;
    }
    return FLASH_SERVICE_OK;
}

flash_service_result_t flash_service_validate_sbl(void)
{
    if (s_state != SBL_COMPLETE) {
        return FLASH_SERVICE_ERR_SEQUENCE;
    }
    if ((sbl_loader_validate(crc32_final(s_dl.crc), true) != 0) ||
        (sbl_loader_call_init() != 0)) {
        return FLASH_SERVICE_ERR_FLASH;
    }
    s_state = SBL_LOADED;
    return FLASH_SERVICE_OK;
}

flash_service_result_t flash_service_write_fingerprint(const uint8_t *data)
{
    const sbl_api_t *api = sbl_loader_api();
    uint32_t i;
    if ((s_state != SBL_LOADED) || (api == 0)) {
        return FLASH_SERVICE_ERR_SEQUENCE;
    }
    if (api->write_fingerprint(data) != SBL_OK) {
        return FLASH_SERVICE_ERR_FLASH;
    }
    for (i = 0U; i < sizeof(s_fingerprint); i++) {
        s_fingerprint[i] = data[i];
    }
    s_state = FINGERPRINT_WRITTEN;
    return FLASH_SERVICE_OK;
}

flash_service_result_t flash_service_erase(uint32_t index, uint32_t addr, int (*progress)(void))
{
    const sbl_api_t *api = sbl_loader_api();
    uint32_t sectors;
    uint32_t step;
    if (api == 0) {
        return FLASH_SERVICE_ERR_CONDITION;
    }
    if (s_state != FINGERPRINT_WRITTEN) {
        return FLASH_SERVICE_ERR_SEQUENCE;
    }
    if (!app_range_matches(index, addr, 1U)) {
        return FLASH_SERVICE_ERR_RANGE;
    }
    sectors = app_table_get(index)->size / AMBOOT_FLASH_SECTOR_SIZE;
    for (step = 0U; step < sectors; step++) {
        int32_t expected = (step + 1U == sectors) ? SBL_OK : SBL_MORE;
        if ((progress() != 0) || (api->erase_segment(index, step) != expected)) {
            return FLASH_SERVICE_ERR_FLASH;
        }
    }
    s_index = index;
    s_state = APP_ERASED;
    return FLASH_SERVICE_OK;
}

flash_service_result_t flash_service_check_crc(uint32_t expected, int (*progress)(void))
{
    uint8_t data[256];
    uint32_t offset = 0U;
    uint32_t crc = AMBOOT_CRC32_INIT;
    if (s_state != APP_COMPLETE) {
        return FLASH_SERVICE_ERR_SEQUENCE;
    }
    while (offset < s_dl.len) {
        uint32_t n = s_dl.len - offset;
        if (n > sizeof(data)) {
            n = sizeof(data);
        }
        if ((progress() != 0) || (hal_flash_read(s_dl.addr + offset, data, n) != 0)) {
            return FLASH_SERVICE_ERR_FLASH;
        }
        crc = crc32_update(crc, data, n);
        offset += n;
    }
    if ((crc32_final(crc) != expected) || (crc32_final(s_dl.crc) != expected)) {
        return FLASH_SERVICE_ERR_FLASH;
    }
    s_state = APP_CRC_OK;
    return FLASH_SERVICE_OK;
}

flash_service_result_t flash_service_finalize(void)
{
    uint8_t fingerprint[AMBOOT_FINGERPRINT_SIZE];
    uint32_t i;
    if (s_state != APP_CRC_OK) {
        return FLASH_SERVICE_ERR_SEQUENCE;
    }
    if (!app_range_matches(s_index, s_dl.addr, s_dl.len) ||
        !app_image_vector_valid(s_index, s_dl.len) ||
        (hal_flash_read(AMBOOT_FINGERPRINT_ADDR, fingerprint, sizeof(fingerprint)) != 0)) {
        return FLASH_SERVICE_ERR_FLASH;
    }
    for (i = 0U; i < sizeof(fingerprint); i++) {
        if (fingerprint[i] != s_fingerprint[i]) {
            return FLASH_SERVICE_ERR_FLASH;
        }
    }
    if (sbl_loader_api()->mark_app_valid(s_index) != SBL_OK) {
        return FLASH_SERVICE_ERR_FLASH;
    }
    boot_mgr_clear_upgrade_request();
    boot_mgr_reset_attempts();
    s_state = APP_COMMITTED;
    return FLASH_SERVICE_OK;
}
