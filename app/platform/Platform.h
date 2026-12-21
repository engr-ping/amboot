#ifndef PLATFORM_H
#define PLATFORM_H

#include <stdint.h>
#include <stdbool.h>

#ifndef FALSE
#define FALSE  (0u)
#endif
#ifndef TRUE
#define TRUE   (1u)
#endif

/*============================================================
 *  Return codes
 *============================================================*/
#define E_OK        (0u)
#define E_NOT_OK    (1u)
#define E_BUSY      (2u)
#define E_TIMEOUT   (3u)

typedef uint8_t Std_ReturnType;

/*============================================================
 *  CAN-related constants
 *============================================================*/
#define CAN_MAX_DLC_CLASSIC  (8u)
#define CAN_MAX_DLC_FD       (64u)

/*============================================================
 *  Critical section
 *  FreeRTOS: use taskENTER_CRITICAL / taskEXIT_CRITICAL
 *  Bare-metal (CMSIS): use __disable_irq / __enable_irq
 *============================================================*/
#ifdef USE_FREERTOS
  #include "FreeRTOS.h"
  #include "task.h"
  #define PLATFORM_ENTER_CRITICAL()    taskENTER_CRITICAL()
  #define PLATFORM_EXIT_CRITICAL()     taskEXIT_CRITICAL()
#elif defined(__arm__)
  #include "cmsis_gcc.h"
  #define PLATFORM_ENTER_CRITICAL()    __disable_irq()
  #define PLATFORM_EXIT_CRITICAL()     __enable_irq()
#else
  /* PC / simulation: no-op critical section */
  #define PLATFORM_ENTER_CRITICAL()    ((void)0)
  #define PLATFORM_EXIT_CRITICAL()     ((void)0)
#endif

/*============================================================
 *  Compile-time assert
 *============================================================*/
#define PLATFORM_STATIC_ASSERT(expr, msg)  _Static_assert(expr, msg)

/*============================================================
 *  Utility macros
 *============================================================*/
#define ARRAY_SIZE(x)   (sizeof(x) / sizeof((x)[0]))
#define BIT(n)          (1UL << (n))
#define MIN(a, b)       ((a) < (b) ? (a) : (b))
#define MAX(a, b)       ((a) > (b) ? (a) : (b))

#endif /* PLATFORM_H */
