/*
 * aboot - RAM SBL loader.
 */
#ifndef ABOOT_SBL_LOADER_H
#define ABOOT_SBL_LOADER_H

#include <stdint.h>
#include <stdbool.h>

typedef enum {
    SBL_LOADER_IDLE = 0,
    SBL_LOADER_RECEIVING,
    SBL_LOADER_READY
} sbl_loader_state_t;

int sbl_loader_begin(uint32_t size);
int sbl_loader_write(uint32_t offset, const uint8_t *data, uint32_t len);
int sbl_loader_validate(uint32_t expected_crc, bool has_crc);
void sbl_loader_jump(void);
void sbl_loader_abort(void);
sbl_loader_state_t sbl_loader_get_state(void);
uint32_t sbl_loader_get_received(void);

#endif /* ABOOT_SBL_LOADER_H */
