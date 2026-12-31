/*
 * amboot (auto mcu bootloader) - host simulation platform configuration.
 *
 * Addresses mirror the S32K144 layout so that the same core logic and the
 * same linker-contract tests can be used on a workstation.
 */
#ifndef AMBOOT_CONFIG_SIM_H
#define AMBOOT_CONFIG_SIM_H

#define AMBOOT_PLATFORM_NAME              "SIM"

#define AMBOOT_FLASH_BASE                 0x00000000UL
#define AMBOOT_FLASH_SIZE                 0x00080000UL
#define AMBOOT_FLASH_SECTOR_SIZE          0x00001000UL
#define AMBOOT_FLASH_WRITE_ALIGN          8U

#define AMBOOT_PBL_BASE                   0x00000000UL
#define AMBOOT_PBL_SIZE                   0x0000C000UL

#define AMBOOT_APP_COUNT                  3U
#define AMBOOT_APP0_BASE                  0x0000C000UL
#define AMBOOT_APP0_SIZE                  0x00060000UL
#define AMBOOT_APP0_ENABLED               1U
#define AMBOOT_APP1_BASE                  0x0006C000UL
#define AMBOOT_APP1_SIZE                  0x00009000UL
#define AMBOOT_APP1_ENABLED               1U
#define AMBOOT_APP2_BASE                  0x00075000UL
#define AMBOOT_APP2_SIZE                  0x00009000UL
#define AMBOOT_APP2_ENABLED               1U

#define AMBOOT_FINGERPRINT_ADDR           0x0007E000UL
#define AMBOOT_PERSIST_ADDR               0x0007F000UL
#define AMBOOT_PERSIST_SIZE               0x00001000UL

#define AMBOOT_BOOT_MGR_ADDR              0x20000000UL
#define AMBOOT_BOOT_MGR_SIZE              64U

#define AMBOOT_RAM_L_BASE                 0x1FFF8000UL
#define AMBOOT_RAM_L_SIZE                 0x00008000UL
#define AMBOOT_RAM_U_BASE                 0x20000000UL
#define AMBOOT_RAM_U_SIZE                 0x00008000UL
#define AMBOOT_RAM_REGION_COUNT           2U

#define AMBOOT_SBL_BASE                   0x1FFF8000UL
#define AMBOOT_SBL_SIZE                   0x00004000UL

#define AMBOOT_CPU_CLOCK_HZ               8000000UL
#define AMBOOT_BUS_CLOCK_HZ               8000000UL

#endif /* AMBOOT_CONFIG_SIM_H */
