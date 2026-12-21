/*
 * aboot - L4 protocol entry point.
 *
 * The interface is owned by the boot core so that L3 does not depend on a
 * concrete UDS implementation.  The UDS layer provides strong definitions.
 */
#ifndef ABOOT_BOOT_PROTOCOL_H
#define ABOOT_BOOT_PROTOCOL_H

void boot_protocol_init(void);
void boot_protocol_poll(void);

#endif /* ABOOT_BOOT_PROTOCOL_H */
