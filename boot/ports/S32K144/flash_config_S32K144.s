/*
 * S32K144 Flash Configuration Field
 * Located at 0x0000_0400 - 0x0000_040F (16 bytes)
 *
 * Byte 0x0400-0x0407: Backdoor Comparison Key (8 bytes, must be 0xFF if unused)
 * Byte 0x0408-0x0409: Program flash protection bytes (FPROT)
 * Byte 0x040A:         Flash Security Register (FSEC)
 *                       0xFE = SEC=10 (unsecured), Freescale/NXP default
 * Byte 0x040B:         Flash Option Register (FOPT)
 *                       0xFF = default (boot from flash)
 * Byte 0x040C:         EEPROM Protection Register (FEPROT)
 * Byte 0x040D:         Data Flash Protection Register (FDPROT)
 */

    .syntax unified
    .section .flash_config, "a"

    /* Backdoor key: all 0xFF (disabled) */
    .byte 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF
    /* FPROT: 0xFFFF — all 1s = no protection
     * Any 0 bit triggers J-Link "Active Kinetis write protection" + mass erase
     */
    .byte 0xFF, 0xFF
    /* FSEC: 0xFE = unsecured (SEC=10), KEYEN=11 (S32K144 offset 0x40A) */
    .byte 0xFE
    /* FOPT: 0x0F — BOOTSRC=00 (boot from flash), NMI disabled, EZPORT disabled
     * FOPT[3:2]=0b00 selects Flash boot — 0xFF would set BOOTSRC=11 (reserved/ROM!)
     */
    .byte 0x0F
    /* FEPROT: 0xFE so J-Link Kinetis FSEC check at 0x40C sees SEC=10 unsecured */
    .byte 0xFE
    /* FDPROT: 0xFF (no data flash protection) */
    .byte 0xFF
