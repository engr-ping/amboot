    .syntax unified
    .cpu cortex-m4
    .thumb

    .global Reset_Handler
    .global Default_Handler

/*------------------------------------------------------------
 *  Vector table
 *------------------------------------------------------------*/
    .section .isr_vector, "a"
    .type g_pfnVectors, %object
    .size g_pfnVectors, .-g_pfnVectors

g_pfnVectors:
    .word _estack                   /* Initial stack pointer */
    .word Reset_Handler             /* Reset */
    .word NMI_Handler               /* NMI */
    .word HardFault_Handler         /* Hard Fault */
    .word MemManage_Handler         /* MPU Fault */
    .word BusFault_Handler          /* Bus Fault */
    .word UsageFault_Handler        /* Usage Fault */
    .word 0                         /* Reserved */
    .word 0                         /* Reserved */
    .word 0                         /* Reserved */
    .word 0                         /* Reserved */
    .word SVC_Handler               /* SVCall */
    .word DebugMon_Handler          /* Debug Monitor */
    .word 0                         /* Reserved */
    .word PendSV_Handler            /* PendSV */
    .word SysTick_Handler           /* SysTick */

    /* External interrupts (placeholder - reset handler jumps to main) */
    .word Default_Handler           /* DMA0 */
    .word Default_Handler           /* DMA1 */
    .word Default_Handler           /* DMA2 */
    .word Default_Handler           /* DMA3 */
    .word Default_Handler           /* DMA4 */
    .word Default_Handler           /* DMA5 */
    .word Default_Handler           /* DMA6 */
    .word Default_Handler           /* DMA7 */
    .word Default_Handler           /* DMA8 */
    .word Default_Handler           /* DMA9 */
    .word Default_Handler           /* DMA10 */
    .word Default_Handler           /* DMA11 */
    .word Default_Handler           /* DMA12 */
    .word Default_Handler           /* DMA13 */
    .word Default_Handler           /* DMA14 */
    .word Default_Handler           /* DMA15 */
    .word Default_Handler           /* MCM */
    .word Default_Handler           /* FTFC */
    .word Default_Handler           /* DMAMUX */
    .word Default_Handler           /* FlexCAN0 */
    .word Default_Handler           /* FlexCAN1 */
    .word Default_Handler           /* FTM0 */
    .word Default_Handler           /* FTM1 */
    .word Default_Handler           /* FTM2 */
    .word Default_Handler           /* FTM3 */
    .word Default_Handler           /* ADC0 */
    .word Default_Handler           /* ADC1 */
    .word Default_Handler           /* LPSPI0 */
    .word Default_Handler           /* LPSPI1 */
    .word Default_Handler           /* LPSPI2 */
    .word Default_Handler           /* PDB0 */
    .word Default_Handler           /* PDB1 */
    .word Default_Handler           /* PORTA */
    .word Default_Handler           /* PORTB */
    .word Default_Handler           /* PORTC */
    .word Default_Handler           /* PORTD */
    .word Default_Handler           /* PORTE */
    .word Default_Handler           /* PDB2 */
    .word Default_Handler           /* LPTMR0 */
    .word Default_Handler           /* SCG */
    .word Default_Handler           /* LPI2C0 */
    .word Default_Handler           /* LPI2C1 */
    .word Default_Handler           /* LPUART0 */
    .word Default_Handler           /* LPUART1 */
    .word Default_Handler           /* LPUART2 */
    .word Default_Handler           /* CMP0 */
    .word Default_Handler           /* WKPU */
    .word Default_Handler           /* RTC */

/*------------------------------------------------------------
 *  Reset Handler
 *------------------------------------------------------------*/
    .section .text.Reset_Handler
    .type Reset_Handler, %function
Reset_Handler:
    /* Enable FPU (CP10/CP11) for the hard-float FreeRTOS port. */
    ldr   r0, =0xE000ED88     /* SCB->CPACR */
    ldr   r1, [r0]
    orr   r1, r1, #(0xF << 20)
    str   r1, [r0]
    dsb
    isb

    /* NOTE: do not touch WDOG here; the PBL normal boot path leaves the
     * watchdog at reset state and the application may configure it later. */

    /* Copy .data section from FLASH to RAM */
    ldr   r0, =_sdata
    ldr   r1, =_edata
    ldr   r2, =_sidata
    b     .L_copy_data_check

.L_copy_data_loop:
    ldr   r3, [r2], #4
    str   r3, [r0], #4

.L_copy_data_check:
    cmp   r0, r1
    blo   .L_copy_data_loop

    /* Zero-fill .bss section */
    ldr   r0, =_sbss
    ldr   r1, =_ebss
    movs  r2, #0
    b     .L_zero_bss_check

.L_zero_bss_loop:
    str   r2, [r0], #4

.L_zero_bss_check:
    cmp   r0, r1
    blo   .L_zero_bss_loop

    /* ---- Vector Table Relocation ---- */
    /* SCB->VTOR = _app_base (APP0 0x0000C000) */
    ldr   r0, =0xE000ED08
    ldr   r1, =_app_base
    str   r1, [r0]
    dsb
    isb

    /* Call main() */
    bl    main

    /* If main returns, loop forever */
    b     .

    .size Reset_Handler, .-Reset_Handler

/*------------------------------------------------------------
 *  Default handler (infinite loop)
 *------------------------------------------------------------*/
    .section .text.Default_Handler
    .type Default_Handler, %function
Default_Handler:
    b     .
    .size Default_Handler, .-Default_Handler

/*------------------------------------------------------------
 *  Weak aliases for exception handlers
 *------------------------------------------------------------*/
    .weak NMI_Handler
    .thumb_set NMI_Handler, Default_Handler

    .weak HardFault_Handler
    .thumb_set HardFault_Handler, Default_Handler

    .weak MemManage_Handler
    .thumb_set MemManage_Handler, Default_Handler

    .weak BusFault_Handler
    .thumb_set BusFault_Handler, Default_Handler

    .weak UsageFault_Handler
    .thumb_set UsageFault_Handler, Default_Handler

    .weak SVC_Handler
    .thumb_set SVC_Handler, Default_Handler

    .weak DebugMon_Handler
    .thumb_set DebugMon_Handler, Default_Handler

    .weak PendSV_Handler
    .thumb_set PendSV_Handler, Default_Handler

    .weak SysTick_Handler
    .thumb_set SysTick_Handler, Default_Handler

    .end
