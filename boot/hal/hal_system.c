#include "hal/hal_system.h"

/* Weak stubs — overridden by port implementation */
__attribute__((weak)) void hal_system_reset(void) { while (1) { } }
__attribute__((weak)) void hal_system_disable_irq(void) { }
__attribute__((weak)) void hal_system_enable_irq(void) { }
__attribute__((weak)) void hal_system_disable_wdog(void) { }
