/*
 * aboot - L4 protocol entry point (strong UDS definitions).
 */
#include "aboot/boot_protocol.h"
#include "protocol/uds_server.h"

void boot_protocol_init(void)
{
    uds_server_init();
}

void boot_protocol_poll(void)
{
    uds_server_poll();
}
