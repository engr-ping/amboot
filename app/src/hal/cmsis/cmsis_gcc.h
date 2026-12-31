/*
 * Minimal CMSIS compatibility header for ARM GCC.
 * Provides __disable_irq, __enable_irq, __NOP, __WFI, __WFE, __SEV, __ISB, __DSB.
 */

#ifndef CMSIS_GCC_H
#define CMSIS_GCC_H

#define __NOP()     __asm__ volatile ("nop")
#define __WFI()     __asm__ volatile ("wfi")
#define __WFE()     __asm__ volatile ("wfe")
#define __SEV()     __asm__ volatile ("sev")
#define __ISB()     __asm__ volatile ("isb" ::: "memory")
#define __DSB()     __asm__ volatile ("dsb" ::: "memory")
#define __DMB()     __asm__ volatile ("dmb" ::: "memory")

static inline uint32_t __get_PRIMASK(void)
{
    uint32_t result;
    __asm__ volatile ("MRS %0, primask" : "=r" (result));
    return result;
}

static inline void __set_PRIMASK(uint32_t priMask)
{
    __asm__ volatile ("MSR primask, %0" :: "r" (priMask) : "memory");
}

static inline void __disable_irq(void)
{
    __asm__ volatile ("cpsid i" ::: "memory");
}

static inline void __enable_irq(void)
{
    __asm__ volatile ("cpsie i" ::: "memory");
}

#endif /* CMSIS_GCC_H */
