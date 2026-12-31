/*
 * amboot (auto mcu bootloader) - application descriptor table and candidate selection.
 */
#ifndef AMBOOT_APP_TABLE_H
#define AMBOOT_APP_TABLE_H

#include <stdint.h>
#include <stdbool.h>

/* Storage bounds, independent of the platform slot count: the PBL app table
 * decides which slots really exist. */
#define AMBOOT_MAX_APPS                   8U
#define AMBOOT_BOOT_MAX_ATTEMPTS          3U

typedef struct {
    uint32_t base_addr;
    uint32_t size;
    uint32_t valid_magic;
    uint32_t enabled;
} AppDescriptor_t;

bool app_table_init(void);
uint32_t app_table_count(void);
const AppDescriptor_t *app_table_get(uint32_t index);

bool app_signature_valid(uint32_t index);
bool app_vector_valid(uint32_t index);
bool app_image_vector_valid(uint32_t index, uint32_t image_size);
bool app_is_valid(uint32_t index);

/* Returns the selected index, or -1 if no candidate exists.  attempt_count
 * receives the stored attempt count when the selected slot is the active
 * one, otherwise zero. */
int32_t app_select_candidate(uint32_t *index, uint32_t *attempt_count);

void app_mark_exhausted(uint32_t index);
void app_clear_exhausted(uint32_t index);
bool app_is_exhausted(uint32_t index);
void app_table_reset_exhausted(void);

bool app_find_by_address(uint32_t addr, uint32_t len, uint32_t *index);

/* Shared active/attempt state stored in the BootManager area. */
bool app_state_get_active_app(uint32_t *index);
bool app_state_set_active_app(uint32_t index);
bool app_state_get_attempt_count(uint32_t *count);
bool app_state_set_attempt_count(uint32_t count);
void app_state_reset_attempts(void);
void app_state_repair(void);

#endif /* AMBOOT_APP_TABLE_H */
