#include "core/boot_manager.h"
#include "uds/uds_server.h"
#include "hal/hal_can.h"
#include "hal/hal_timer.h"
#include "config/bootloader_config.h"

/* FRDM-S32K144 LED: Red=PTD15, Green=PTD16, Blue=PTB0 (active low) */
#define PCC_PORTD        (*(volatile uint32_t*)0x40065030UL)
#define PCC_CGC          (1UL << 31UL)
#define PORTD_PCR15      (*(volatile uint32_t*)0x4004C03CUL)
#define PORTD_PCR16      (*(volatile uint32_t*)0x4004C040UL)
#define PTD_PDOR         (*(volatile uint32_t*)0x4004C000UL)
#define PTD_PSOR         (*(volatile uint32_t*)0x4004C004UL)
#define PTD_PCOR         (*(volatile uint32_t*)0x4004C008UL)
#define PTD_PDDR         (*(volatile uint32_t*)0x4004C014UL)

static void led_init(void)
{
    PCC_PORTD |= PCC_CGC;                        /* Enable PORTD clock */
    PORTD_PCR15 = 0x00000100u;                   /* ALT1 = GPIO */
    PORTD_PCR16 = 0x00000100u;                   /* ALT1 = GPIO */
    PTD_PDDR |= (1u << 15u) | (1u << 16u);       /* Output */
    PTD_PSOR = (1u << 15u) | (1u << 16u);        /* Start OFF (active low) */
}

static void led_toggle(void)
{
    static uint32_t led_state = 0u;
    led_state ^= 1u;
    if (led_state) {
        PTD_PCOR = (1u << 15u);  /* Red ON */
    } else {
        PTD_PSOR = (1u << 15u);  /* Red OFF */
    }
}

static void delay_loops(uint32_t n)
{
    for (volatile uint32_t i = 0u; i < n; i++) {
        __asm__("nop");
    }
}

int main(void)
{
    bl_init();

    led_init();
    delay_loops(500000u);

    if (bl_check_mode() == BOOT_MODE_APP) {
        /* App valid — blink 3 times then jump (~1s per phase @8MHz SIRC) */
        for (int i = 0; i < 3; i++) {
            PTD_PCOR = (1u << 15u);
            delay_loops(800000u);
            PTD_PSOR = (1u << 15u);
            delay_loops(800000u);
        }
        bl_jump_to_app();
        /* Should not reach here */
        while (1) {}
    }

    /* App not valid — blink fast then stay in bootloader UDS */
    for (int i = 0; i < 5; i++) {
        PTD_PCOR = (1u << 16u);  /* Green ON */
        delay_loops(200000u);
        PTD_PSOR = (1u << 16u);  /* Green OFF */
        delay_loops(200000u);
    }

    /* Stay in bootloader — run UDS server */
    can_bitrate_config_t can_cfg = {
        .nominal_bitrate = 500000,
        .data_bitrate    = 2000000,
        .fd_mode         = 1,
    };
    hal_can_init(&can_cfg);
    hal_can_set_filter(BL_CAN_PHY_REQUEST_ID, 0x7FFu, BL_CAN_ID_EXTENDED);

    uds_server_init();

    while (1) {
        uds_server_poll();
        led_toggle();
        delay_loops(200000u);
    }

    return 0;
}
