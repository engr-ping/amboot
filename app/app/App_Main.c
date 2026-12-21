#include <stdint.h>
#include "aboot/aboot_app.h"

/* FRDM-S32K144 RGB LED: Red=PTD15, Green=PTD16, Blue=PTB0 (all active low)
 * App uses GREEN (PTD16) fast blink to distinguish from bootloader RED */
#define PCC_PORTD        (*(volatile uint32_t*)0x40065030UL)
#define PCC_CGC          (1UL << 31UL)
#define PORTD_PCR16      (*(volatile uint32_t*)0x4004C040UL)
#define PTD_PSOR         (*(volatile uint32_t*)0x4004C004UL)
#define PTD_PCOR         (*(volatile uint32_t*)0x4004C008UL)
#define PTD_PDDR         (*(volatile uint32_t*)0x4004C014UL)
#define LED_PIN          (1u << 16u)

static void led_init(void)
{
    PCC_PORTD |= PCC_CGC;
    PORTD_PCR16 = 0x00000100u;            /* ALT1 = GPIO */
    PTD_PDDR |= LED_PIN;                  /* Output */
    PTD_PSOR  = LED_PIN;                  /* Start OFF */
}

static void delay_ms(uint32_t ms)
{
    for (volatile uint32_t i = 0u; i < ms * 800u; i++) {
        __asm__("nop");
    }
}

/* Application main entry — called from main() in Platform.c */
void App_Main(void)
{
    led_init();

    /* aboot contract: survive the ~1 s startup window, then confirm the boot
     * once so attempt_count is cleared.  In a production RTOS application
     * move this into a 1 s one-shot task/timer after all critical init. */
    delay_ms(1000u);
    aboot_app_boot_confirm();

    while (1) {
        PTD_PCOR = LED_PIN;               /* ON */
        delay_ms(100u);
        PTD_PSOR = LED_PIN;               /* OFF */
        delay_ms(100u);
    }
}
