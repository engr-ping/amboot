#ifndef BOOT_JUMP_H
#define BOOT_JUMP_H

#include <stdint.h>

/* Boot flag in last word of RAM — preserved across soft reset */
#define BOOT_FLAG_ADDR   (*(volatile uint32_t *)0x1FFFFFFCu)
#define BOOT_FLAG_MAGIC  (0xDEADBEEFu)
#ifndef APP_START_ADDR
#define APP_START_ADDR   0x00008000u
#endif

static inline void boot_jump_set_flag(void) {
    BOOT_FLAG_ADDR = BOOT_FLAG_MAGIC;
}

static inline void boot_jump_clear_flag(void) {
    BOOT_FLAG_ADDR = 0x00000000u;
}

static inline uint8_t boot_jump_check_flag(void) {
    return (BOOT_FLAG_ADDR == BOOT_FLAG_MAGIC) ? 1u : 0u;
}

/* NVIC_SystemReset equivalent */
static inline void system_reset(void) {
    __asm__ volatile ("dsb" ::: "memory");
    *(volatile uint32_t *)0xE000ED0C = (0x05FAu << 16) | (1u << 2);
    __asm__ volatile ("dsb" ::: "memory");
    while (1) { }
}

#endif /* BOOT_JUMP_H */
