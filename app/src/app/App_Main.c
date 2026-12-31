#include <stdint.h>
#include "amboot/amboot_app.h"
#include "hal/hal_clock.h"
#include "hal/hal_comm.h"
#include "hal/hal_pinmux.h"
#include "hal/hal_wdog.h"
#include "App_Led.h"
#include "App_Main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "Uds.h"

static void diag_task(void *arg)
{
    const TickType_t start = xTaskGetTickCount();
    bool confirmed = false;
    (void)arg;

    Uds_Init();
    for (;;) {
        Uds_MainFunction();
        if (!confirmed && (xTaskGetTickCount() - start >= pdMS_TO_TICKS(1000U))) {
            amboot_app_boot_confirm();
            confirmed = true;
        }
        vTaskDelay(pdMS_TO_TICKS(1U));
    }
}

/* TEMPORARY bus-fault diagnosis: make write faults precise and keep BusFault out of HardFault. */
#define AMBOOT_DIAG_ACTLR        (*(volatile uint32_t *)0xE000E008UL)
#define AMBOOT_DIAG_SHCSR        (*(volatile uint32_t *)0xE000ED24UL)
#define AMBOOT_DIAG_DISDEFWBUF   (1UL << 1)
#define AMBOOT_DIAG_BUSFAULTENA  (1UL << 17)

static void diag_precise_busfault(void)
{
    AMBOOT_DIAG_ACTLR |= AMBOOT_DIAG_DISDEFWBUF;
    AMBOOT_DIAG_SHCSR |= AMBOOT_DIAG_BUSFAULTENA;
}

bool App_Main(void)
{
    diag_precise_busfault();
    hal_wdog_init();
    hal_clock_init();
    hal_pinmux_init();
    App_Led_Init();
    if (hal_comm_init() != 0) {
        return false;
    }

    return (xTaskCreate(diag_task, "Diag", 512U, NULL, tskIDLE_PRIORITY + 2U, NULL) == pdPASS) &&
           (xTaskCreate(App_Led_Task, "LED", 256U, NULL, tskIDLE_PRIORITY + 1U, NULL) == pdPASS);
}
