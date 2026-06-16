#ifndef FLASH_LAYOUT_H
#define FLASH_LAYOUT_H

/* Deprecated: use bootloader_config.h directly.
 * flash_layout.h kept for compatibility — re-exports config. */
#include "config/bootloader_config.h"

#define FLASH_REGION_BOOTLOADER_BASE    BL_FLASH_BASE
#define FLASH_REGION_BOOTLOADER_SIZE    BL_FLASH_SIZE
#define FLASH_REGION_APP_BASE           BL_APP_BASE
#define FLASH_REGION_APP_SIZE           BL_APP_MAX_SIZE
#define FLASH_REGION_FLAG_BASE          BL_APP_FLAG_ADDR
#define FLASH_REGION_FLAG_SIZE          4u

#endif /* FLASH_LAYOUT_H */
