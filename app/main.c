#include "core/boot_manager.h"
#include "uds/uds_server.h"
#include "hal/hal_can.h"
#include "hal/hal_timer.h"
#include "config/bootloader_config.h"

int main(void)
{
    bl_init();

    if (bl_check_mode() == BOOT_MODE_APP) {
        bl_jump_to_app();
        /* Should not reach here */
        while (1) {}
    }

    /* Stay in bootloader — run UDS server */
    can_bitrate_config_t can_cfg = {
        .nominal_bitrate = 500000,
        .data_bitrate    = 2000000,
        .fd_mode         = 1,
    };
    hal_can_init(&can_cfg);
    hal_can_set_filter(BL_CAN_PHY_REQUEST_ID, 0x7FFu, BL_CAN_ID_EXTENDED);

    uds_server_init();

    while (1) {
        uds_server_poll();
    }

    return 0;
}
