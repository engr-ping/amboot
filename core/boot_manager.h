#ifndef BOOT_MANAGER_H
#define BOOT_MANAGER_H

#include <stdint.h>

typedef enum {
    BOOT_MODE_APP = 0,
    BOOT_MODE_BL,
} boot_mode_t;

void     bl_init(void);
boot_mode_t bl_check_mode(void);
uint8_t  bl_app_is_valid(void);
void     bl_jump_to_app(void);
void     bl_reset(void);

#endif /* BOOT_MANAGER_H */
