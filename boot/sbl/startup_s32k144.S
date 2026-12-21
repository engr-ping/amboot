/*
 * aboot - S32K144 SBL startup code.
 *
 * Minimal Cortex-M4F startup:
 *   - vector table with a default handler for every exception/IRQ
 *   - copy .data from _sidata to _sdata.._edata (flat RAM image: self-copy)
 *   - zero .bss (_sbss.._ebss)
 *   - call sbl_main()
 *
 * Deliberately does NOT call SystemInit, initialise peripherals or write
 * SCB->VTOR.  The PBL sets VTOR to the SBL base before jumping here, and the
 * SBL must preserve that setting.
 */

    .syntax unified
    .cpu cortex-m4
    .thumb

    .section .isr_vector, "a", %progbits
    .align 2
    .global g_pfnVectors
    .type g_pfnVectors, %object
g_pfnVectors:
    .word _estack                 /*  0: Initial MSP (0x20008000) */
    .word Reset_Handler           /*  1: Reset */
    .word NMI_Handler             /*  2: NMI */
    .word HardFault_Handler       /*  3: HardFault */
    .word MemManage_Handler       /*  4: MemManage */
    .word BusFault_Handler        /*  5: BusFault */
    .word UsageFault_Handler      /*  6: UsageFault */
    .word 0                       /*  7: Reserved */
    .word 0                       /*  8: Reserved */
    .word 0                       /*  9: Reserved */
    .word 0                       /* 10: Reserved */
    .word SVCall_Handler          /* 11: SVCall */
    .word DebugMon_Handler        /* 12: DebugMonitor */
    .word 0                       /* 13: Reserved */
    .word PendSV_Handler          /* 14: PendSV */
    .word SysTick_Handler         /* 15: SysTick */
    .rept 240
    .word Default_Handler         /* 16..255: External interrupts */
    .endr
    .size g_pfnVectors, . - g_pfnVectors

    .section .text.Reset_Handler, "ax", %progbits
    .align 2
    .global Reset_Handler
    .type Reset_Handler, %function
    .thumb_func
Reset_Handler:
    /* Copy .data words.  In the flat SBL image _sidata == _sdata, so the
     * equality check below makes this a harmless no-op. */
    ldr     r0, =_sidata
    ldr     r1, =_sdata
    ldr     r2, =_edata
    cmp     r0, r1
    beq     .Ldata_done
.Ldata_copy:
    cmp     r1, r2
    bcs     .Ldata_done
    ldr     r3, [r0], #4
    str     r3, [r1], #4
    b       .Ldata_copy
.Ldata_done:

    /* Zero .bss words. */
    ldr     r0, =_sbss
    ldr     r1, =_ebss
    movs    r2, #0
.Lbss_loop:
    cmp     r0, r1
    bcs     .Lbss_done
    str     r2, [r0], #4
    b       .Lbss_loop
.Lbss_done:

    /* Enter the flash-mode core; sbl_main reinitialises all peripherals. */
    bl      sbl_main

.Lsbl_hang:
    b       .Lsbl_hang
    .size Reset_Handler, . - Reset_Handler
    .ltorg

    .section .text.Default_Handler, "ax", %progbits
    .align 2
    .global Default_Handler
    .type Default_Handler, %function
    .thumb_func
Default_Handler:
.Ldefault_hang:
    b       .Ldefault_hang
    .size Default_Handler, . - Default_Handler

    /* Weak aliases: a strong C handler with the same name may override them. */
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
    .weak SVCall_Handler
    .thumb_set SVCall_Handler, Default_Handler
    .weak DebugMon_Handler
    .thumb_set DebugMon_Handler, Default_Handler
    .weak PendSV_Handler
    .thumb_set PendSV_Handler, Default_Handler
    .weak SysTick_Handler
    .thumb_set SysTick_Handler, Default_Handler
