#include "Platform.h"
#include "App_Main.h"

/* Platform initialization stub — extend as needed */
void Platform_Init(void)
{
}

/*-------------------------------------------------------------
 *  FreeRTOS hook functions (weak definitions)
 *-------------------------------------------------------------*/

void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    (void)xTask;
    (void)pcTaskName;
    /* Halt on stack overflow */
    while (1) { __asm__ volatile ("bkpt #0"); }
}

void vApplicationMallocFailedHook(void)
{
    /* Halt on malloc failure */
    while (1) { __asm__ volatile ("bkpt #0"); }
}

/*-------------------------------------------------------------
 *  Main entry point
 *  Called from startup assembly Reset_Handler.
 *-------------------------------------------------------------*/
int main(void)
{
    /* Initialize platform */
    Platform_Init();

    /* Initialize application (VHAL, CanIf, COM, UDS) */
    App_Main();

    /* Start FreeRTOS scheduler — does not return */
    vTaskStartScheduler();

    /* Should never reach here */
    while (1) { __asm__ volatile ("bkpt #0"); }
}
