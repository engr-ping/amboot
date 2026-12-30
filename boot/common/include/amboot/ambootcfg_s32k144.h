/*
 * amboot (auto mcu bootloader) - S32K144 platform configuration.
 *
 * Flash: 512 KB @ 0x0000_0000, 4 KB sectors.
 * RAM:   SRAM_L 32 KB @ 0x1FFF_8000, SRAM_U 32 KB @ 0x2000_0000.
 */
#ifndef AMBOOT_CONFIG_S32K144_H
#define AMBOOT_CONFIG_S32K144_H

#define AMBOOT_PLATFORM_NAME              "S32K144"

/* Flash geometry */
#define AMBOOT_FLASH_BASE                 0x00000000UL
#define AMBOOT_FLASH_SIZE                 0x00080000UL
#define AMBOOT_FLASH_SECTOR_SIZE          0x00001000UL
#define AMBOOT_FLASH_WRITE_ALIGN          8U

/* PBL */
#define AMBOOT_PBL_BASE                   0x00000000UL
#define AMBOOT_PBL_SIZE                   0x0000C000UL

/* Application slots, ordered by priority (index 0 = highest). */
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
/* Optional persistent mirror (last 4 KB sector). */
#define AMBOOT_PERSIST_ADDR               0x0007F000UL
#define AMBOOT_PERSIST_SIZE               0x00001000UL

/* Shared BootManager area: first 64 bytes of SRAM_U. */
#define AMBOOT_BOOT_MGR_ADDR              0x20000000UL
#define AMBOOT_BOOT_MGR_SIZE              64U

/* RAM regions. */
#define AMBOOT_RAM_L_BASE                 0x1FFF8000UL
#define AMBOOT_RAM_L_SIZE                 0x00008000UL
#define AMBOOT_RAM_U_BASE                 0x20000000UL
#define AMBOOT_RAM_U_SIZE                 0x00008000UL
#define AMBOOT_RAM_REGION_COUNT           2U

/* SBL execution area (first 16 KB of SRAM_L). */
#define AMBOOT_SBL_BASE                   0x1FFF8000UL
#define AMBOOT_SBL_SIZE                   0x00004000UL

/* Default clock tree: SIRC 8 MHz, bus clock 8 MHz (divided by 1). */
#ifdef AMBOOT_CLOCK_MCAL_PLL48
/* PBL clock tree through MCAL: SOSC 8 MHz -> SPLL -> core/bus 48 MHz. */
#define AMBOOT_CPU_CLOCK_HZ               48000000UL
#define AMBOOT_BUS_CLOCK_HZ               48000000UL
#else
#define AMBOOT_CPU_CLOCK_HZ               8000000UL
#define AMBOOT_BUS_CLOCK_HZ               8000000UL
#endif

#endif /* AMBOOT_CONFIG_S32K144_H */
