#ifndef AMBOOT_FLASH_SERVICE_H
#define AMBOOT_FLASH_SERVICE_H

#include <stdint.h>
#include <stdbool.h>

typedef enum {
    FLASH_SERVICE_OK = 0,
    FLASH_SERVICE_ERR_PARAM,
    FLASH_SERVICE_ERR_SEQUENCE,
    FLASH_SERVICE_ERR_RANGE,
    FLASH_SERVICE_ERR_BSC,
    FLASH_SERVICE_ERR_FLASH,
    FLASH_SERVICE_ERR_SIZE,
    FLASH_SERVICE_ERR_CONDITION
} flash_service_result_t;

void flash_service_init(void);
void flash_service_abort(void);
bool flash_service_download_active(void);
bool flash_service_committed(void);
flash_service_result_t flash_service_begin_download(uint32_t addr, uint32_t len, int (*progress)(void));
flash_service_result_t flash_service_transfer(uint8_t bsc, const uint8_t *data, uint32_t len);
flash_service_result_t flash_service_transfer_exit(void);
flash_service_result_t flash_service_validate_sbl(void);
flash_service_result_t flash_service_write_fingerprint(const uint8_t *data);
flash_service_result_t flash_service_erase(uint32_t index, uint32_t addr, int (*progress)(void));
flash_service_result_t flash_service_check_crc(uint32_t expected, int (*progress)(void));
flash_service_result_t flash_service_finalize(void);

#endif
