/*
 * aboot HAL - diagnostic transport.
 *
 * The CAN transport exposes frames rather than a byte stream because ISO-TP
 * needs the CAN identifier and DLC.  A UART port can implement the same
 * interface by using one virtual identifier.
 */
#ifndef HAL_COMM_H
#define HAL_COMM_H

#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint32_t id;
    uint8_t  dlc;
    bool     extended;
    bool     fd;
    uint8_t  data[64];
} hal_comm_frame_t;

int hal_comm_init(void);
int hal_comm_send(const hal_comm_frame_t *frame, uint32_t timeout_ms);
int hal_comm_recv(hal_comm_frame_t *frame, uint32_t timeout_ms);

#endif /* HAL_COMM_H */
