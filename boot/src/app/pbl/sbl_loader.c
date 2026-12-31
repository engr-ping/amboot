/*
 * amboot (auto mcu bootloader) - RAM SBL loader.
 *
 * The PBL receives the SBL image over UDS and writes it directly into the
 * SRAM_L execution window.  No flash staging is used.  The image is linked
 * at AMBOOT_SBL_BASE and starts with the SBL function table (sbl_api.h).
 *
 * The PBL never jumps into the SBL: it validates the table and then calls
 * its entries (architecture §9.1).  The table is used only on the target;
 * host builds use the native SBL only after validating the same wire image.
 */
#include "amboot/sbl_loader.h"
#include "amboot/ambootcfg.h"
#include "amboot/crc32.h"
#include "amboot/sbl_api.h"
#include "hal/hal_memory.h"

typedef struct {
    uint32_t base;
    uint32_t size;
    uint32_t received;
    uint32_t crc;
    sbl_loader_state_t state;
    bool api_ready;
} sbl_loader_context_t;

static sbl_loader_context_t s_loader;

static bool sbl_fn_word_valid(uint32_t word, uint32_t image_base, uint32_t image_end)
{
    uint32_t addr = word & ~1UL;

    return ((word & 1UL) != 0UL) && (addr >= image_base + AMBOOT_SBL_API_WORDS * 4U) &&
           (addr <= image_end - 2U);
}

static const sbl_api_t *sbl_image_api(void)
{
#if defined(AMBOOT_PLATFORM_S32K144)
    return (const sbl_api_t *)(uintptr_t)AMBOOT_SBL_BASE;
#else
    return &g_sbl_api;
#endif
}

int sbl_loader_begin(uint32_t size)
{
    int result = -1;

    if ((size >= 8U) && (size <= AMBOOT_SBL_SIZE)) {
        s_loader.base = AMBOOT_SBL_BASE;
        s_loader.size = size;
        s_loader.received = 0U;
        s_loader.crc = AMBOOT_CRC32_INIT;
        s_loader.state = SBL_LOADER_RECEIVING;
        s_loader.api_ready = false;
        result = 0;
    }

    return result;
}

int sbl_loader_write(uint32_t offset, const uint8_t *data, uint32_t len)
{
    int result = -1;

    if ((s_loader.state == SBL_LOADER_RECEIVING) &&
        (data != 0) &&
        (len > 0U) &&
        (offset == s_loader.received) &&
        (offset < s_loader.size) &&
        (len <= (s_loader.size - offset))) {
        if (hal_ram_write(s_loader.base + offset, data, len) == 0) {
            s_loader.crc = crc32_update(s_loader.crc, data, len);
            s_loader.received += len;
            if (s_loader.received == s_loader.size) {
                s_loader.state = SBL_LOADER_READY;
            }
            result = 0;
        }
    }

    return result;
}

int sbl_loader_validate(uint32_t expected_crc, bool has_crc)
{
    uint32_t api[AMBOOT_SBL_API_WORDS];
    uint32_t image_end;
    uint32_t i;

    uint8_t block[128];
    uint32_t crc;
    uint32_t offset;
    uint32_t stored_crc;

    if (((s_loader.state != SBL_LOADER_READY) &&
         (s_loader.state != SBL_LOADER_LOADED)) ||
        (s_loader.size < sizeof(api)) ||
        (s_loader.received != s_loader.size)) {
        return -1;
    }

    if (has_crc && (crc32_final(s_loader.crc) != expected_crc)) {
        return -2;
    }

    if (hal_ram_read(s_loader.base, (uint8_t *)api, sizeof(api)) != 0) {
        return -1;
    }

    if ((api[0] != AMBOOT_SBL_API_MAGIC) ||
        (api[1] != AMBOOT_SBL_API_VERSION) ||
        (api[2] != s_loader.size)) {
        return -1;
    }

    stored_crc = api[SBL_API_IDX_CRC];
    api[SBL_API_IDX_CRC] = 0U;
    crc = crc32_update(AMBOOT_CRC32_INIT, (const uint8_t *)api, sizeof(api));
    for (offset = sizeof(api); offset < s_loader.size; offset += sizeof(block)) {
        uint32_t len = s_loader.size - offset;
        if (len > sizeof(block)) {
            len = sizeof(block);
        }
        if (hal_ram_read(s_loader.base + offset, block, len) != 0) {
            return -1;
        }
        crc = crc32_update(crc, block, len);
    }
    if (crc32_final(crc) != stored_crc) {
        return -2;
    }

    image_end = s_loader.base + s_loader.size;
    for (i = SBL_API_IDX_INIT; i < AMBOOT_SBL_API_WORDS; i++) {
        bool optional = (AMBOOT_PERSIST_ENABLED == 0) &&
                        ((i == SBL_API_IDX_PERSIST_SAVE) || (i == SBL_API_IDX_PERSIST_ERASE));

        if ((api[i] == 0U) && optional) {
            continue;
        }
        if (!sbl_fn_word_valid(api[i], s_loader.base, image_end)) {
            return -1;
        }
    }

    s_loader.state = SBL_LOADER_LOADED;
    return 0;
}

int sbl_loader_call_init(void)
{
    const sbl_api_t *api = sbl_image_api();

    if ((s_loader.state != SBL_LOADER_LOADED) || (api == 0)) {
        return -1;
    }

    if (api->init() != SBL_OK) {
        return -1;
    }

    s_loader.api_ready = true;
    return 0;
}

const sbl_api_t *sbl_loader_api(void)
{
    if (s_loader.state != SBL_LOADER_LOADED) {
        return 0;
    }

    /* Lazy: the SBL driver is initialised on first use after validation. */
    if (!s_loader.api_ready && (sbl_loader_call_init() != 0)) {
        return 0;
    }

    return sbl_image_api();
}

void sbl_loader_abort(void)
{
    s_loader.state = SBL_LOADER_IDLE;
    s_loader.received = 0U;
    s_loader.crc = AMBOOT_CRC32_INIT;
    s_loader.api_ready = false;
}

sbl_loader_state_t sbl_loader_get_state(void)
{
    return s_loader.state;
}

uint32_t sbl_loader_get_received(void)
{
    return s_loader.received;
}
