/*
 * amboot (auto mcu bootloader) - L4 protocol entry point.
 *
 * The interface is owned by the boot core so that L3 does not depend on a
 * concrete UDS implementation.  The UDS layer provides strong definitions.
 */
#ifndef AMBOOT_BOOT_PROTOCOL_H
#define AMBOOT_BOOT_PROTOCOL_H

void boot_protocol_init(void);
void boot_protocol_poll(void);

#endif /* AMBOOT_BOOT_PROTOCOL_H */
