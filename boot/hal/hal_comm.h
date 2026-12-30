/*
 * amboot (auto mcu bootloader) HAL - diagnostic transport.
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

/*
 * Identifier + payload-buffer interface (classic CAN, 0..8 data bytes).
 *
 * hal_comm_send_raw(): build one frame from an identifier and a payload buffer
 *   and send it. Returns 0 on success, -1 on invalid arguments or failure.
 *   Rejects len > 8, a NULL buffer with len > 0, and identifiers that do not
 *   fit the frame format (11-bit standard, 29-bit extended).
 *
 * hal_comm_recv_raw(): receive one frame and return its identifier, format,
 *   DLC and payload. `data` must point to at least 8 bytes. Returns 0 when a
 *   frame was received, -1 on timeout or invalid arguments.
 */
static inline int hal_comm_send_raw(uint32_t id,
                                    bool extended,
                                    const uint8_t *data,
                                    uint8_t len,
                                    uint32_t timeout_ms)
{
    hal_comm_frame_t frame;
    uint8_t i;

    if ((len > 8U) || ((data == 0) && (len > 0U))) {
        return -1;
    }
    if ((!extended && (id > 0x7FFU)) || (extended && (id > 0x1FFFFFFFU))) {
        return -1;
    }
    frame.id = id;
    frame.dlc = len;
    frame.extended = extended;
    frame.fd = false;
    for (i = 0U; i < len; i++) {
        frame.data[i] = data[i];
    }
    return hal_comm_send(&frame, timeout_ms);
}

static inline int hal_comm_recv_raw(uint32_t *id,
                                    bool *extended,
                                    uint8_t *data,
                                    uint8_t *len,
                                    uint32_t timeout_ms)
{
    hal_comm_frame_t frame;
    uint8_t i;

    if ((id == 0) || (extended == 0) || (data == 0) || (len == 0)) {
        return -1;
    }
    if (hal_comm_recv(&frame, timeout_ms) != 0) {
        return -1;
    }
    if (frame.fd || (frame.dlc > 8U)) {
        return -1;
    }
    *id = frame.id;
    *extended = frame.extended;
    *len = frame.dlc;
    for (i = 0U; i < frame.dlc; i++) {
        data[i] = frame.data[i];
    }
    return 0;
}

#endif /* HAL_COMM_H */
