#ifndef HAL_CAN_H
#define HAL_CAN_H

#include <stdint.h>

typedef enum {
    CAN_FRAME_CLASSIC = 0,
    CAN_FRAME_FD_NO_BRS,
    CAN_FRAME_FD_WITH_BRS,
} can_frame_type_t;

typedef struct {
    uint32_t          id;
    uint8_t           extended;
    can_frame_type_t  type;
    uint8_t           dlc;
    uint8_t           data[64];
} can_frame_t;

typedef struct {
    uint32_t nominal_bitrate;
    uint32_t data_bitrate;
    uint8_t  fd_mode;
} can_bitrate_config_t;

int hal_can_init(const can_bitrate_config_t *config);
int hal_can_deinit(void);
int hal_can_send(const can_frame_t *frame, uint32_t timeout_ms);
int hal_can_recv(can_frame_t *frame, uint32_t timeout_ms);
int hal_can_set_filter(uint32_t id, uint32_t mask, uint8_t extended);

#endif /* HAL_CAN_H */
