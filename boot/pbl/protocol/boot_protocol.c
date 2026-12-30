/*
 * amboot (auto mcu bootloader) - L4 protocol entry point (strong UDS definitions).
 */
#include "amboot/boot_protocol.h"
#include "pbl/protocol/uds_server.h"

void boot_protocol_init(void)
{
    uds_server_init();
}

void boot_protocol_poll(void)
{
    uds_server_poll();
}
