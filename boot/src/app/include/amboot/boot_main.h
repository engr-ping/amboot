/*
 * amboot (auto mcu bootloader) - boot decision and flash-mode entry.
 */
#ifndef AMBOOT_BOOT_MAIN_H
#define AMBOOT_BOOT_MAIN_H

#include <stdint.h>

typedef enum {
    AMBOOT_DECISION_JUMP = 0,
    AMBOOT_DECISION_FLASH
} amboot_boot_decision_t;

typedef enum {
    AMBOOT_BOOT_STATE_WINDOW = 0, /* 20 ms start-up window, flag checked every tick */
    AMBOOT_BOOT_STATE_FLASH       /* flash mode: protocol polled every tick */
} amboot_boot_state_t;

/* Pure decision function: updates attempt_count/active_app_index when the
 * result is AMBOOT_DECISION_JUMP.  Does not jump. */
amboot_boot_decision_t boot_decide(uint32_t *app_index);

/* Initialises or repairs the BootManager shared state. */
void boot_state_ensure_initialized(void);

/* PBL main: initialises the boot manager, then runs the 1 ms state-machine
 * loop forever.  It jumps to a valid application at the end of the window. */
void boot_main(void);

/* State machine (one call = one 1 ms tick). */
void boot_main_init(void);
void boot_main_step(void);
amboot_boot_state_t boot_main_get_state(void);

/* Flash-mode entry: the only place where peripherals are initialised. */
void boot_flash_mode_init(void);
void boot_flash_mode_step(void);

#endif /* AMBOOT_BOOT_MAIN_H */
