#include "Platform.h"
#include "Osal.h"
#include "CanIf.h"
#include "Vhal_Can.h"
#include "Com.h"
#include "Uds.h"

/*
 * App_DiagTask — diagnostic processing task.
 *
 * In a real FreeRTOS system this would be a task function:
 *   void App_DiagTask(void *pvParameters) { for(;;) { ... } }
 *
 * For PC-side testing we expose it as a single-call function
 * that polls VHAL and runs UDS/COM main functions.
 */
void App_DiagTask(void)
{
    /* Poll VHAL to deliver RX/TX callbacks */
    Vhal_Can_Poll();

    /* Run UDS periodic processing (timeouts, pending responses) */
    Uds_MainFunction();

    /* Run COM periodic processing */
    Com_MainFunction();
}
