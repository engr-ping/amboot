/*
 * aboot - boot decision and flash-mode entry.
 */
#ifndef ABOOT_BOOT_MAIN_H
#define ABOOT_BOOT_MAIN_H

#include <stdint.h>

typedef enum {
    ABOOT_DECISION_JUMP = 0,
    ABOOT_DECISION_FLASH
} aboot_boot_decision_t;

/* Pure decision function: updates attempt_count/active_app_index when the
 * result is ABOOT_DECISION_JUMP.  Does not jump. */
aboot_boot_decision_t boot_decide(uint32_t *app_index);

/* Full boot flow.  Jumps to a valid application or never returns because it
 * enters the flash-mode loop. */
void boot_main(void);

/* Flash-mode entry: the only place where peripherals are initialised. */
void boot_flash_mode_init(void);
void boot_flash_mode_loop(void);

#endif /* ABOOT_BOOT_MAIN_H */
