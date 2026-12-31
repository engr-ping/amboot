/*
 * amboot (auto mcu bootloader) - simulation-wide reset.
 */
#include "sim_board.h"
#include "hal/hal_flash.h"

/* Counters live in their respective PAL modules; reset is implemented by
 * re-initialising the simulation-owned state and relying on test setup to
 * clear the counters it cares about.  Keeping this function small avoids
 * cross-module dependencies. */
void sim_reset_all(void)
{
    sim_flash_reset();
    sim_ram_reset();
    sim_time_advance(0U);
    sim_can_reset();
}
