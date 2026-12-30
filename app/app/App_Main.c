#include <stdint.h>
#include "amboot/amboot_app.h"
#include "hal/hal_clock.h"
#include "hal/hal_comm.h"
#include "hal/hal_pinmux.h"
#include "hal/hal_wdog.h"
#include "S32K144_GPIO.h"
#include "S32K144_PORT.h"
#include "S32K144_PCC.h"
#include "App_Main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "Uds.h"

/* FRDM-S32K144 RGB LED: Red=PTD15, Green=PTD16, Blue=PTB0 (all active low)
 * App uses GREEN (PTD16) fast blink to distinguish from bootloader RED */
#define LED_PIN          (1u << 16u)

static void led_init(void)
{
    IP_PCC->PCCn[PCC_PORTD_INDEX] |= PCC_PCCn_CGC_MASK;
    IP_PORTD->PCR[16] = PORT_PCR_MUX(1U);
    IP_PTD->PDDR |= LED_PIN;
    IP_PTD->PSOR = LED_PIN;
}

static void diag_task(void *arg)
{
    const TickType_t start = xTaskGetTickCount();
    bool confirmed = false;
    (void)arg;

    Uds_Init();
    for (;;) {
        hal_wdog_feed();
        Uds_MainFunction();
        if (!confirmed && (xTaskGetTickCount() - start >= pdMS_TO_TICKS(1000U))) {
            amboot_app_boot_confirm();
            confirmed = true;
        }
        vTaskDelay(pdMS_TO_TICKS(1U));
    }
}

static void led_task(void *arg)
{
    TickType_t last_toggle = xTaskGetTickCount();
    (void)arg;
    for (;;) {
        (void)xTaskDelayUntil(&last_toggle, pdMS_TO_TICKS(2000U));
        IP_PTD->PTOR = LED_PIN;
    }
}

bool App_Main(void)
{
    hal_wdog_init();
    hal_clock_init();
    hal_pinmux_init();
    led_init();
    if (hal_comm_init() != 0) {
        return false;
    }

    return (xTaskCreate(diag_task, "Diag", 512U, NULL, tskIDLE_PRIORITY + 2U, NULL) == pdPASS) &&
           (xTaskCreate(led_task, "LED", 256U, NULL, tskIDLE_PRIORITY + 1U, NULL) == pdPASS);
}
