/*
 * aboot - host simulation platform configuration.
 *
 * Addresses mirror the S32K144 layout so that the same core logic and the
 * same linker-contract tests can be used on a workstation.
 */
#ifndef ABOOT_CONFIG_SIM_H
#define ABOOT_CONFIG_SIM_H

#define ABOOT_PLATFORM_NAME              "SIM"

#define ABOOT_FLASH_BASE                 0x00000000UL
#define ABOOT_FLASH_SIZE                 0x00080000UL
#define ABOOT_FLASH_SECTOR_SIZE          0x00001000UL
#define ABOOT_FLASH_WRITE_ALIGN          8U

#define ABOOT_PBL_BASE                   0x00000000UL
#define ABOOT_PBL_SIZE                   0x0000C000UL

#define ABOOT_APP_COUNT                  3U
#define ABOOT_APP0_BASE                  0x0000C000UL
#define ABOOT_APP0_SIZE                  0x00028000UL
#define ABOOT_APP0_ENABLED               1U
#define ABOOT_APP1_BASE                  0x00034000UL
#define ABOOT_APP1_SIZE                  0x00028000UL
#define ABOOT_APP1_ENABLED               1U
#define ABOOT_APP2_BASE                  0x0005C000UL
#define ABOOT_APP2_SIZE                  0x00023000UL
#define ABOOT_APP2_ENABLED               1U

#define ABOOT_PERSIST_ADDR               0x0007F000UL
#define ABOOT_PERSIST_SIZE               0x00001000UL

#define ABOOT_BOOT_MGR_ADDR              0x20000000UL
#define ABOOT_BOOT_MGR_SIZE              64U

#define ABOOT_RAM_L_BASE                 0x1FFF8000UL
#define ABOOT_RAM_L_SIZE                 0x00008000UL
#define ABOOT_RAM_U_BASE                 0x20000000UL
#define ABOOT_RAM_U_SIZE                 0x00008000UL
#define ABOOT_RAM_REGION_COUNT           2U

#define ABOOT_SBL_BASE                   0x1FFF8000UL
#define ABOOT_SBL_SIZE                   0x00004000UL

#define ABOOT_CPU_CLOCK_HZ               8000000UL
#define ABOOT_BUS_CLOCK_HZ               8000000UL

#endif /* ABOOT_CONFIG_SIM_H */
