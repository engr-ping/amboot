/*
 * amboot (auto mcu bootloader) - host simulation board hooks.
 */
#ifndef AMBOOT_SIM_BOARD_H
#define AMBOOT_SIM_BOARD_H

#include <stdint.h>
#include <stdbool.h>
#include "hal/hal_comm.h"

typedef void (*sim_control_hook_t)(uint32_t pc, bool reset);

void sim_reset_all(void);

/* Flash / RAM test helpers. */
void sim_flash_reset(void);
void sim_flash_set_read_delay(uint32_t ms);
void sim_flash_set(uint32_t addr, const uint8_t *data, uint32_t len);
const uint8_t *sim_flash_ptr(uint32_t addr);
void sim_ram_reset(void);
void sim_ram_set(uint32_t addr, const uint8_t *data, uint32_t len);
const uint8_t *sim_ram_ptr(uint32_t addr);

/* Control transfer hooks. */
void sim_set_control_hook(sim_control_hook_t hook);
uint32_t sim_get_last_jump_pc(void);
uint32_t sim_get_last_vtor(void);
uint32_t sim_get_last_msp(void);
uint32_t sim_get_reset_count(void);
uint32_t sim_get_irq_disable_count(void);

/* Peripheral initialisation counters (zero on the normal boot path). */
uint32_t sim_get_clock_init_count(void);
uint32_t sim_get_pinmux_init_count(void);
uint32_t sim_get_comm_init_count(void);
uint32_t sim_get_wdog_init_count(void);
uint32_t sim_get_wdog_disable_count(void);
uint32_t sim_get_irq_init_count(void);
uint32_t sim_get_time_init_count(void);

/* Simulated time. */
void sim_time_advance(uint32_t ms);
/* Total busy-wait milliseconds requested by hal_busy_delay_ms(). */
uint32_t sim_get_busy_delay_ms(void);

/* Simulated CAN. */
void sim_can_reset(void);
void sim_can_inject(uint32_t id,
                    const uint8_t *data,
                    uint32_t len,
                    bool extended);
void sim_can_inject_fd(uint32_t id,
                       const uint8_t *data,
                       uint32_t len,
                       bool extended,
                       bool fd);
/* Test convenience: automatically queue a CTS flow-control frame on the
 * request ID whenever the ECU transmits an ISO-TP first frame. */
void sim_can_set_auto_fc(bool enable, uint8_t block_size, uint8_t st_min);
bool sim_can_pop_tx(hal_comm_frame_t *frame);
uint32_t sim_can_tx_count(void);

#endif /* AMBOOT_SIM_BOARD_H */
