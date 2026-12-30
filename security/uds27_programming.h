#ifndef UDS27_PROGRAMMING_H
#define UDS27_PROGRAMMING_H

#include <stdint.h>

/* Bench profile only. Replace both endpoints before production. */
#define UDS27_PROGRAMMING_SIZE 16U

static inline void uds27_programming_key(const uint8_t *seed, uint8_t *key)
{
    static const uint8_t mask[] = { 0xA5U, 0xA5U, 0x5AU, 0x5AU };
    uint32_t i;
    for (i = 0U; i < UDS27_PROGRAMMING_SIZE; i++) {
        key[i] = seed[i] ^ mask[i % sizeof(mask)];
    }
}

#endif
