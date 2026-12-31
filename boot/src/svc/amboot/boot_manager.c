/*
 * amboot (auto mcu bootloader) - BootManager shared area.
 *
 * Write order is inverse first, then value.  A reader that observes a torn
 * write sees a value/inverse mismatch and rejects the field.
 */
#include "amboot/boot_manager.h"
#include "amboot/compiler.h"
#include "hal/hal_system.h"

#define BOOT_MGR_RESERVED_WORDS  6U

volatile BootManager_t g_boot_mgr AMBOOT_SECTION(".boot_mgr") AMBOOT_USED;

static bool boot_mgr_field_valid(uint32_t value, uint32_t inverse)
{
    return ((value ^ inverse) == 0xFFFFFFFFUL);
}

static bool boot_mgr_reset_response_valid(uint32_t response)
{
    return (response == AMBOOT_BOOT_RESET_RSP_NONE) ||
           (response == AMBOOT_BOOT_RESET_RSP_HARD) ||
           (response == AMBOOT_BOOT_RESET_RSP_KEY_OFF_ON) ||
           (response == AMBOOT_BOOT_RESET_RSP_SOFT);
}

void boot_mgr_write_pair(volatile uint32_t *field,
                         volatile uint32_t *inv,
                         uint32_t value)
{
    if ((field != 0) && (inv != 0)) {
        *inv = ~value;
        hal_dmb();
        *field = value;
        hal_dmb();
    }
}

bool boot_mgr_read_pair(const volatile uint32_t *field,
                        const volatile uint32_t *inv,
                        uint32_t *value)
{
    bool ok = false;
    uint32_t first;
    uint32_t second;

    if ((field != 0) && (inv != 0) && (value != 0)) {
        first = *field;
        hal_dmb();
        second = *inv;
        hal_dmb();
        if (boot_mgr_field_valid(first, second)) {
            *value = first;
            ok = true;
        }
    }

    return ok;
}

bool boot_mgr_is_valid(void)
{
    uint32_t magic = 0U;
    bool ok;

    ok = boot_mgr_read_pair(&g_boot_mgr.struct_magic,
                            &g_boot_mgr.struct_magic_inv,
                            &magic);
    return (ok && (magic == AMBOOT_BOOT_MGR_STRUCT_MAGIC));
}

void boot_mgr_init(void)
{
    uint32_t i;

    boot_mgr_write_pair(&g_boot_mgr.upgrade_request,
                        &g_boot_mgr.upgrade_request_inv,
                        AMBOOT_BOOT_REQ_NONE);
    boot_mgr_write_pair(&g_boot_mgr.active_app_index,
                        &g_boot_mgr.active_app_index_inv,
                        AMBOOT_BOOT_MGR_INVALID_APP);
    boot_mgr_write_pair(&g_boot_mgr.attempt_count,
                        &g_boot_mgr.attempt_count_inv,
                        0U);
    boot_mgr_write_pair(&g_boot_mgr.reset_response,
                        &g_boot_mgr.reset_response_inv,
                        AMBOOT_BOOT_RESET_RSP_NONE);

    for (i = 0U; i < BOOT_MGR_RESERVED_WORDS; i++) {
        g_boot_mgr.reserved[i] = 0U;
    }

    /* Publish the structure last. */
    boot_mgr_write_pair(&g_boot_mgr.struct_magic,
                        &g_boot_mgr.struct_magic_inv,
                        AMBOOT_BOOT_MGR_STRUCT_MAGIC);
}

void boot_mgr_init_if_needed(void)
{
    uint32_t value = 0U;
    bool upgrade_requested = false;

    if (!boot_mgr_is_valid()) {
        boot_mgr_init();
    } else {
        if (!boot_mgr_read_pair(&g_boot_mgr.upgrade_request,
                                &g_boot_mgr.upgrade_request_inv,
                                &value)) {
            boot_mgr_write_pair(&g_boot_mgr.upgrade_request,
                                &g_boot_mgr.upgrade_request_inv,
                                AMBOOT_BOOT_REQ_NONE);
        } else if ((value != AMBOOT_BOOT_REQ_NONE) &&
                   (value != AMBOOT_BOOT_REQ_UPGRADE)) {
            boot_mgr_write_pair(&g_boot_mgr.upgrade_request,
                                &g_boot_mgr.upgrade_request_inv,
                                AMBOOT_BOOT_REQ_NONE);
        } else {
            upgrade_requested = (value == AMBOOT_BOOT_REQ_UPGRADE);
        }

        if (!boot_mgr_read_pair(&g_boot_mgr.active_app_index,
                                &g_boot_mgr.active_app_index_inv,
                                &value)) {
            boot_mgr_write_pair(&g_boot_mgr.active_app_index,
                                &g_boot_mgr.active_app_index_inv,
                                AMBOOT_BOOT_MGR_INVALID_APP);
        } else if ((value != AMBOOT_BOOT_MGR_INVALID_APP) &&
                   (value >= AMBOOT_MAX_APPS)) {
            boot_mgr_write_pair(&g_boot_mgr.active_app_index,
                                &g_boot_mgr.active_app_index_inv,
                                AMBOOT_BOOT_MGR_INVALID_APP);
        } else {
            /* Value is acceptable. */
        }

        if (!boot_mgr_read_pair(&g_boot_mgr.attempt_count,
                                &g_boot_mgr.attempt_count_inv,
                                &value)) {
            boot_mgr_write_pair(&g_boot_mgr.attempt_count,
                                &g_boot_mgr.attempt_count_inv,
                                0U);
        } else if (value > AMBOOT_BOOT_MAX_ATTEMPTS) {
            boot_mgr_write_pair(&g_boot_mgr.attempt_count,
                                &g_boot_mgr.attempt_count_inv,
                                0U);
        } else {
            /* Value is acceptable. */
        }

        if (!boot_mgr_read_pair(&g_boot_mgr.reset_response,
                                &g_boot_mgr.reset_response_inv,
                                &value)) {
            boot_mgr_write_pair(&g_boot_mgr.reset_response,
                                &g_boot_mgr.reset_response_inv,
                                AMBOOT_BOOT_RESET_RSP_NONE);
        } else if (!boot_mgr_reset_response_valid(value) ||
                   !upgrade_requested) {
            boot_mgr_write_pair(&g_boot_mgr.reset_response,
                                &g_boot_mgr.reset_response_inv,
                                AMBOOT_BOOT_RESET_RSP_NONE);
        } else {
            /* Value is acceptable. */
        }
    }
}

bool boot_mgr_get_upgrade_request(uint32_t *request)
{
    return boot_mgr_read_pair(&g_boot_mgr.upgrade_request,
                              &g_boot_mgr.upgrade_request_inv,
                              request);
}

bool boot_mgr_set_upgrade_request(uint32_t request)
{
    bool ok = false;

    if ((request == AMBOOT_BOOT_REQ_NONE) ||
        (request == AMBOOT_BOOT_REQ_UPGRADE)) {
        boot_mgr_write_pair(&g_boot_mgr.upgrade_request,
                            &g_boot_mgr.upgrade_request_inv,
                            request);
        ok = true;
    }

    return ok;
}

bool boot_mgr_get_active_app(uint32_t *index)
{
    return boot_mgr_read_pair(&g_boot_mgr.active_app_index,
                              &g_boot_mgr.active_app_index_inv,
                              index);
}

bool boot_mgr_set_active_app(uint32_t index)
{
    bool ok = false;

    if ((index == AMBOOT_BOOT_MGR_INVALID_APP) || (index < AMBOOT_MAX_APPS)) {
        boot_mgr_write_pair(&g_boot_mgr.active_app_index,
                            &g_boot_mgr.active_app_index_inv,
                            index);
        ok = true;
    }

    return ok;
}

bool boot_mgr_get_attempt_count(uint32_t *count)
{
    return boot_mgr_read_pair(&g_boot_mgr.attempt_count,
                              &g_boot_mgr.attempt_count_inv,
                              count);
}

bool boot_mgr_set_attempt_count(uint32_t count)
{
    bool ok = false;

    if (count <= AMBOOT_BOOT_MAX_ATTEMPTS) {
        boot_mgr_write_pair(&g_boot_mgr.attempt_count,
                            &g_boot_mgr.attempt_count_inv,
                            count);
        ok = true;
    }

    return ok;
}

bool boot_mgr_get_reset_response(uint32_t *response)
{
    return boot_mgr_read_pair(&g_boot_mgr.reset_response,
                              &g_boot_mgr.reset_response_inv,
                              response);
}

bool boot_mgr_set_reset_response(uint32_t response)
{
    bool ok = false;

    if (boot_mgr_reset_response_valid(response)) {
        boot_mgr_write_pair(&g_boot_mgr.reset_response,
                            &g_boot_mgr.reset_response_inv,
                            response);
        ok = true;
    }

    return ok;
}

void boot_mgr_clear_upgrade_request(void)
{
    (void)boot_mgr_set_upgrade_request(AMBOOT_BOOT_REQ_NONE);
    boot_mgr_clear_reset_response();
}

void boot_mgr_clear_reset_response(void)
{
    (void)boot_mgr_set_reset_response(AMBOOT_BOOT_RESET_RSP_NONE);
}

void boot_mgr_reset_attempts(void)
{
    (void)boot_mgr_set_attempt_count(0U);
}
