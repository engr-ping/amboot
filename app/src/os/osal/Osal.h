#ifndef OSAL_H
#define OSAL_H

#include "Platform.h"
#include "Platform_Cfg.h"

#if USE_OSAL

/*============================================================
 *  FreeRTOS type stubs (for PC-side compilation without
 *  actual FreeRTOS headers). When building for target with
 *  real FreeRTOS, define USE_FRERTOS before including.
 *============================================================*/
#ifndef USE_FREERTOS

#include <pthread.h>
#include <semaphore.h>
#include <time.h>

/* POSIX handle types — use pointer types for dynamic allocation */
typedef sem_t*    Osal_SemaphoreHandle;
typedef pthread_mutex_t* Osal_MutexHandle;

/* Queue handle (opaque) */
typedef void*     Osal_QueueHandle;

/* Timer callback type */
typedef void (*Osal_TimerCallback)(void* arg);

/* Timer handle (opaque) */
typedef void*     Osal_TimerHandle;

#else

#include "FreeRTOS.h"
#include "queue.h"
#include "semphr.h"
#include "timers.h"

typedef QueueHandle_t       Osal_QueueHandle;
typedef SemaphoreHandle_t   Osal_SemaphoreHandle;
typedef SemaphoreHandle_t   Osal_MutexHandle;
typedef TimerHandle_t       Osal_TimerHandle;

typedef void (*Osal_TimerCallback)(Osal_TimerHandle xTimer);

#endif /* !USE_FREERTOS */


/*============================================================
 *  Queue API
 *============================================================*/
Osal_QueueHandle Osal_QueueCreate(uint32_t length, uint32_t itemSize);
void             Osal_QueueDelete(Osal_QueueHandle queue);
bool             Osal_QueueSend(Osal_QueueHandle queue, const void* item, uint32_t timeoutMs);
bool             Osal_QueueReceive(Osal_QueueHandle queue, void* buffer, uint32_t timeoutMs);


/*============================================================
 *  Semaphore API (binary)
 *============================================================*/
Osal_SemaphoreHandle Osal_SemaphoreCreate(void);
void                 Osal_SemaphoreDelete(Osal_SemaphoreHandle sem);
bool                 Osal_SemaphoreTake(Osal_SemaphoreHandle sem, uint32_t timeoutMs);
void                 Osal_SemaphoreGive(Osal_SemaphoreHandle sem);


/*============================================================
 *  Mutex API
 *============================================================*/
Osal_MutexHandle Osal_MutexCreate(void);
void             Osal_MutexDelete(Osal_MutexHandle mutex);
bool             Osal_MutexTake(Osal_MutexHandle mutex, uint32_t timeoutMs);
void             Osal_MutexGive(Osal_MutexHandle mutex);


/*============================================================
 *  Timer API (one-shot or auto-reload)
 *============================================================*/
Osal_TimerHandle Osal_TimerCreate(const char* name, uint32_t periodMs,
                                  bool autoReload, void* context,
                                  Osal_TimerCallback callback);
void Osal_TimerDelete(Osal_TimerHandle timer);
bool Osal_TimerStart(Osal_TimerHandle timer, uint32_t timeoutMs);
bool Osal_TimerStop(Osal_TimerHandle timer, uint32_t timeoutMs);
bool Osal_TimerReset(Osal_TimerHandle timer, uint32_t timeoutMs);


/*============================================================
 *  Tick / time
 *============================================================*/
uint32_t Osal_GetTickMs(void);

#endif /* USE_OSAL */

#endif /* OSAL_H */
