#ifndef CHIP_S32K144_H
#define CHIP_S32K144_H

/* S32K144 memory layout: 512KB flash, 64KB RAM, 32KB bootloader */
#define CHIP_FLASH_BASE      0x00000000u
#define CHIP_FLASH_SIZE      0x00080000u
#define CHIP_RAM_BASE        0x1FFF0000u
#define CHIP_RAM_SIZE        0x00010000u
#define CHIP_SECTOR_SIZE     4096u
#define CHIP_BL_SIZE         0x00008000u
#define CHIP_APP_BASE        (CHIP_FLASH_BASE + CHIP_BL_SIZE)
#define CHIP_APP_MAX_SIZE    (CHIP_FLASH_SIZE - CHIP_BL_SIZE)

#endif /* CHIP_S32K144_H */
