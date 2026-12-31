#include "Dio.h"
#include "App_Led.h"
#include "FreeRTOS.h"
#include "task.h"

/* FRDM-S32K144 (2017) RGB LED (active low): Red=PTB4, Green=PTB5, Blue=PTE8.
 * The task cycles Red -> Green -> Blue, one LED on at a time, 2 s per colour. */
#define APP_LED_PHASE_COUNT 3U
#define APP_LED_PHASE_MS    2000U

static const Dio_ChannelType s_led_channels[APP_LED_PHASE_COUNT] = {
    DioConf_DioChannel_DioChannel_PTB4,
    DioConf_DioChannel_DioChannel_PTB5,
    DioConf_DioChannel_DioChannel_PTE8,
};

static void led_all_off(void)
{
    uint8 i;
    for (i = 0U; i < APP_LED_PHASE_COUNT; i++) {
        Dio_WriteChannel(s_led_channels[i], STD_HIGH);
    }
}

void App_Led_Init(void)
{
    /* Direction and mux come from the Port config applied in hal_pinmux_init(). */
    led_all_off();
}

void App_Led_Task(void *arg)
{
    TickType_t last_wake = xTaskGetTickCount();
    uint8 phase = 0U;
    (void)arg;
    for (;;) {
        led_all_off();
        Dio_WriteChannel(s_led_channels[phase], STD_LOW);
        phase = (uint8)((phase + 1U) % APP_LED_PHASE_COUNT);
        (void)xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(APP_LED_PHASE_MS));
    }
}
