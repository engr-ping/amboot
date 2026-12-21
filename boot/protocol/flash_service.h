/*
 * aboot - flash programming service used by the UDS layer.
 *
 * The PBL target is the SBL RAM window in SRAM_L.  The SBL target is one of
 * the application slots in P-Flash.  Application data is staged into full
 * 8-byte phrases before programming and the final partial phrase is padded
 * with 0xFF.
 */
#ifndef ABOOT_FLASH_SERVICE_H
#define ABOOT_FLASH_SERVICE_H

#include <stdint.h>
#include <stdbool.h>

typedef enum {
    FLASH_SERVICE_OK = 0,
    FLASH_SERVICE_ERR_PARAM = -1,
    FLASH_SERVICE_ERR_SEQUENCE = -2,
    FLASH_SERVICE_ERR_RANGE = -3,
    FLASH_SERVICE_ERR_BSC = -4,
    FLASH_SERVICE_ERR_CRC = -5,
    FLASH_SERVICE_ERR_FLASH = -6
} flash_service_result_t;

void flash_service_init(void);
void flash_service_abort(void);
bool flash_service_download_active(void);
uint32_t flash_service_get_expected_bsc(void);
uint32_t flash_service_get_received(void);

/* Validate a download target.  For the SBL, slot_index receives the matching
 * application slot. */
flash_service_result_t flash_service_check_download(uint32_t addr,
                                                    uint32_t len,
                                                    uint32_t *slot_index);

/* Start a download and arm the block sequence counter at 1.  For the SBL,
 * erase==true erases the whole target application slot first. */
flash_service_result_t flash_service_begin_download(uint32_t addr,
                                                    uint32_t len,
                                                    bool erase);

/* Accept one TransferData block.  Returns FLASH_SERVICE_ERR_BSC when the
 * block sequence counter does not match the expected value. */
flash_service_result_t flash_service_transfer(uint8_t bsc,
                                              const uint8_t *data,
                                              uint32_t len);

/* Finish RequestTransferExit.  All requested bytes must have been received.
 * crc is an optional 4-byte big-endian CRC32 of the downloaded data. */
flash_service_result_t flash_service_transfer_exit(const uint8_t *crc,
                                                   uint32_t crc_len,
                                                   uint32_t *crc_out);

/* Routine 0x31 0xFF01 final validation.  In the PBL it validates the SBL and
 * leaves it ready to jump; in the SBL it verifies flash, writes the valid
 * magic phrase and clears the upgrade/attempt state. */
flash_service_result_t flash_service_finalize(const uint8_t *crc,
                                              uint32_t crc_len);

/* Routine 0x31 0xFF00 / 0xFF02 erase.  params may contain one optional slot
 * index byte; an empty parameter means all enabled application slots. */
flash_service_result_t flash_service_erase(const uint8_t *params,
                                           uint32_t params_len);

#endif /* ABOOT_FLASH_SERVICE_H */
