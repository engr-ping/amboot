#include "Platform.h"
#include "App_Main.h"
#include "Osal.h"
#include "amboot/amboot_app.h"
#include "amboot/ambootcfg.h"
#include "hal/hal_system.h"
#include "hal/hal_time.h"

/* The diagnostic image omits this phrase; the SBL commits it after verification. */
static const uint32_t app_validity[2] __attribute__((section(".app_validity"), used)) = {
    0xFFFFFFFFUL, AMBOOT_APP_VALID_MAGIC
};

/* FreeRTOS owns SysTick. UDS and the RTD CAN timeout use the same clock. */
_Static_assert(configTICK_RATE_HZ == 1000U, "APP diagnostics require a 1 ms tick");
uint32_t hal_time_get_ms(void)
{
    return Osal_GetTickMs();
}

static void return_to_boot(void)
{
    amboot_app_request_upgrade();
    hal_retention_prepare();
    hal_system_reset();
}

void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    (void)xTask;
    (void)pcTaskName;
    /* Halt on stack overflow */
    while (1) { __asm__ volatile ("bkpt #0"); }
}

void vApplicationMallocFailedHook(void)
{
    return_to_boot();
}

/*-------------------------------------------------------------
 *  Main entry point
 *  Called from startup assembly Reset_Handler.
 *-------------------------------------------------------------*/
int main(void)
{
    if (App_Main()) {
        vTaskStartScheduler();
    }
    return_to_boot();
}
