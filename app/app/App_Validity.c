#include <stdint.h>

#define APP_VALIDITY_CRC_PLACEHOLDER 0x00000000u
#define APP_VALIDITY_MAGIC           0xDEADBEEFu

const uint32_t app_validity_words[2] __attribute__((section(".app_validity"), used)) = {
    APP_VALIDITY_CRC_PLACEHOLDER,
    APP_VALIDITY_MAGIC,
};
