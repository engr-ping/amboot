/*
 * amboot (auto mcu bootloader) - S32K144 pin mux via RTD Port_Ci_Port_Ip (flash mode only).
 *
 * Pin settings: the board table board/Port_Ci_Port_Ip_Cfg.c (BOARD_InitPins,
 * CAN0 RX/TX on PTE4/PTE5 ALT5).  It is the only pin-setting source.
 * The PORT clock is gated by the clock HAL (hal_clock), not here.
 */
#include "hal/hal_pinmux.h"
#include "Port_Ci_Port_Ip.h"
#include "Port_Ci_Port_Ip_Cfg.h"

void hal_pinmux_init(void)
{
    (void)Port_Ci_Port_Ip_Init(NUM_OF_CONFIGURED_PINS_BOARD_InitPins,
                               g_pin_mux_InitConfigArr_BOARD_InitPins);
}
