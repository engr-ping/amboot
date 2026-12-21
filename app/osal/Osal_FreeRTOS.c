#define _GNU_SOURCE
#include "Osal.h"

#if USE_OSAL

#include <stdlib.h>
#include <string.h>

#if !defined(USE_FREERTOS)

#include <stdio.h>
#include <sys/time.h>
#include <unistd.h>
#include <errno.h>

/*---------- internal queue ----------*/
typedef struct {
    uint8_t*       buffer;
    uint32_t       length;
    uint32_t       itemSize;
    uint32_t       head;
    uint32_t       count;
    uint32_t       capacity;
    pthread_mutex_t mutex;
    sem_t           notEmpty;
    sem_t           notFull;
} QueueImpl;

Osal_QueueHandle Osal_QueueCreate(uint32_t length, uint32_t itemSize)
{
    QueueImpl* q = (QueueImpl*)calloc(1, sizeof(QueueImpl));
    if (!q) return NULL;
    q->buffer   = (uint8_t*)calloc(length, itemSize);
    if (!q->buffer) { free(q); return NULL; }
    q->length   = length;
    q->itemSize = itemSize;
    q->capacity = length;
    q->head     = 0;
    q->count    = 0;
    pthread_mutex_init(&q->mutex, NULL);
    sem_init(&q->notEmpty, 0, 0);
    sem_init(&q->notFull, 0, (unsigned int)length);
    return (Osal_QueueHandle)q;
}

void Osal_QueueDelete(Osal_QueueHandle queue)
{
    if (!queue) return;
    QueueImpl* q = (QueueImpl*)queue;
    pthread_mutex_destroy(&q->mutex);
    sem_destroy(&q->notEmpty);
    sem_destroy(&q->notFull);
    free(q->buffer);
    free(q);
}

bool Osal_QueueSend(Osal_QueueHandle queue, const void* item, uint32_t timeoutMs)
{
    if (!queue || !item) return false;
    QueueImpl* q = (QueueImpl*)queue;

    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_nsec += (long)timeoutMs * 1000000L;
    ts.tv_sec  += ts.tv_nsec / 1000000000L;
    ts.tv_nsec %= 1000000000L;

    if (sem_timedwait(&q->notFull, &ts) != 0) return false;

    pthread_mutex_lock(&q->mutex);
    uint32_t pos = (q->head + q->count) % q->capacity;
    memcpy(q->buffer + pos * q->itemSize, item, q->itemSize);
    q->count++;
    pthread_mutex_unlock(&q->mutex);
    sem_post(&q->notEmpty);
    return true;
}

bool Osal_QueueReceive(Osal_QueueHandle queue, void* buffer, uint32_t timeoutMs)
{
    if (!queue || !buffer) return false;
    QueueImpl* q = (QueueImpl*)queue;

    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_nsec += (long)timeoutMs * 1000000L;
    ts.tv_sec  += ts.tv_nsec / 1000000000L;
    ts.tv_nsec %= 1000000000L;

    if (sem_timedwait(&q->notEmpty, &ts) != 0) return false;

    pthread_mutex_lock(&q->mutex);
    memcpy(buffer, q->buffer + q->head * q->itemSize, q->itemSize);
    q->head = (q->head + 1) % q->capacity;
    q->count--;
    pthread_mutex_unlock(&q->mutex);
    sem_post(&q->notFull);
    return true;
}

/*---------- Semaphore ----------*/
Osal_SemaphoreHandle Osal_SemaphoreCreate(void)
{
    sem_t* sem = (sem_t*)malloc(sizeof(sem_t));
    if (sem) sem_init(sem, 0, 0);
    return sem;
}

void Osal_SemaphoreDelete(Osal_SemaphoreHandle sem)
{
    if (sem) { sem_destroy(sem); free(sem); }
}

bool Osal_SemaphoreTake(Osal_SemaphoreHandle sem, uint32_t timeoutMs)
{
    if (!sem) return false;
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_nsec += (long)timeoutMs * 1000000L;
    ts.tv_sec  += ts.tv_nsec / 1000000000L;
    ts.tv_nsec %= 1000000000L;
    return (sem_timedwait(sem, &ts) == 0);
}

void Osal_SemaphoreGive(Osal_SemaphoreHandle sem)
{
    if (sem) sem_post(sem);
}

/*---------- Mutex ----------*/
Osal_MutexHandle Osal_MutexCreate(void)
{
    pthread_mutex_t* m = (pthread_mutex_t*)malloc(sizeof(pthread_mutex_t));
    if (m) {
        pthread_mutexattr_t attr;
        pthread_mutexattr_init(&attr);
        pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
        pthread_mutex_init(m, &attr);
        pthread_mutexattr_destroy(&attr);
    }
    return m;
}

void Osal_MutexDelete(Osal_MutexHandle mutex)
{
    if (mutex) { pthread_mutex_destroy(mutex); free(mutex); }
}

bool Osal_MutexTake(Osal_MutexHandle mutex, uint32_t timeoutMs)
{
    if (!mutex) return false;
    (void)timeoutMs;
    return (pthread_mutex_lock(mutex) == 0);
}

void Osal_MutexGive(Osal_MutexHandle mutex)
{
    if (mutex) pthread_mutex_unlock(mutex);
}

/*---------- Timer ----------*/
typedef struct {
    pthread_t          thread;
    Osal_TimerCallback callback;
    void*              context;
    uint32_t           periodMs;
    bool               autoReload;
    volatile bool      running;
    volatile bool      stopReq;
    char               name[32];
} TimerImpl;

static void* timer_thread(void* arg)
{
    TimerImpl* t = (TimerImpl*)arg;
    do {
        usleep(t->periodMs * 1000);
        if (t->stopReq) break;
        if (t->callback) t->callback(t->context);
    } while (t->autoReload && !t->stopReq);
    t->running = false;
    return NULL;
}

Osal_TimerHandle Osal_TimerCreate(const char* name, uint32_t periodMs,
                                  bool autoReload, void* context,
                                  Osal_TimerCallback callback)
{
    TimerImpl* t = (TimerImpl*)calloc(1, sizeof(TimerImpl));
    if (!t) return NULL;
    t->callback   = callback;
    t->context    = context;
    t->periodMs   = periodMs;
    t->autoReload = autoReload;
    t->running    = false;
    t->stopReq    = false;
    strncpy(t->name, name ? name : "tmr", sizeof(t->name) - 1);
    return (Osal_TimerHandle)t;
}

void Osal_TimerDelete(Osal_TimerHandle timer)
{
    if (!timer) return;
    TimerImpl* t = (TimerImpl*)timer;
    t->stopReq = true;
    if (t->running) pthread_join(t->thread, NULL);
    free(t);
}

bool Osal_TimerStart(Osal_TimerHandle timer, uint32_t timeoutMs)
{
    (void)timeoutMs;
    if (!timer) return false;
    TimerImpl* t = (TimerImpl*)timer;
    if (t->running) return false;
    t->stopReq = false;
    t->running = true;
    return (pthread_create(&t->thread, NULL, timer_thread, t) == 0);
}

bool Osal_TimerStop(Osal_TimerHandle timer, uint32_t timeoutMs)
{
    (void)timeoutMs;
    if (!timer) return false;
    TimerImpl* t = (TimerImpl*)timer;
    if (!t->running) return false;
    t->stopReq = true;
    pthread_join(t->thread, NULL);
    t->running = false;
    return true;
}

bool Osal_TimerReset(Osal_TimerHandle timer, uint32_t timeoutMs)
{
    if (!timer) return false;
    TimerImpl* t = (TimerImpl*)timer;
    if (t->running) Osal_TimerStop(timer, timeoutMs);
    return Osal_TimerStart(timer, timeoutMs);
}

/*---------- Tick ----------*/
uint32_t Osal_GetTickMs(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)(ts.tv_sec * 1000UL + ts.tv_nsec / 1000000UL);
}

#else /* USE_FREERTOS */

/*============================================================
 *  FreeRTOS-based OSAL implementation
 *============================================================*/

/*---------- Queue (wrapper around FreeRTOS queue) ----------*/
Osal_QueueHandle Osal_QueueCreate(uint32_t length, uint32_t itemSize)
{
    return (Osal_QueueHandle)xQueueCreate(length, itemSize);
}

void Osal_QueueDelete(Osal_QueueHandle queue)
{
    if (queue) vQueueDelete((QueueHandle_t)queue);
}

bool Osal_QueueSend(Osal_QueueHandle queue, const void* item, uint32_t timeoutMs)
{
    if (!queue || !item) return false;
    TickType_t ticks = (timeoutMs == 0xFFFFFFFFU) ? portMAX_DELAY : pdMS_TO_TICKS(timeoutMs);
    return (xQueueSend((QueueHandle_t)queue, item, ticks) == pdTRUE);
}

bool Osal_QueueReceive(Osal_QueueHandle queue, void* buffer, uint32_t timeoutMs)
{
    if (!queue || !buffer) return false;
    TickType_t ticks = (timeoutMs == 0xFFFFFFFFU) ? portMAX_DELAY : pdMS_TO_TICKS(timeoutMs);
    return (xQueueReceive((QueueHandle_t)queue, buffer, ticks) == pdTRUE);
}

/*---------- Semaphore (binary, via FreeRTOS counting semaphore) ----------*/
Osal_SemaphoreHandle Osal_SemaphoreCreate(void)
{
    return (Osal_SemaphoreHandle)xSemaphoreCreateCounting(1, 0);
}

void Osal_SemaphoreDelete(Osal_SemaphoreHandle sem)
{
    if (sem) vSemaphoreDelete((SemaphoreHandle_t)sem);
}

bool Osal_SemaphoreTake(Osal_SemaphoreHandle sem, uint32_t timeoutMs)
{
    if (!sem) return false;
    TickType_t ticks = (timeoutMs == 0xFFFFFFFFU) ? portMAX_DELAY : pdMS_TO_TICKS(timeoutMs);
    return (xSemaphoreTake((SemaphoreHandle_t)sem, ticks) == pdTRUE);
}

void Osal_SemaphoreGive(Osal_SemaphoreHandle sem)
{
    if (sem) xSemaphoreGive((SemaphoreHandle_t)sem);
}

/*---------- Mutex (via FreeRTOS binary semaphore) ----------*/
Osal_MutexHandle Osal_MutexCreate(void)
{
    return (Osal_MutexHandle)xSemaphoreCreateBinary();
}

void Osal_MutexDelete(Osal_MutexHandle mutex)
{
    if (mutex) vSemaphoreDelete((SemaphoreHandle_t)mutex);
}

bool Osal_MutexTake(Osal_MutexHandle mutex, uint32_t timeoutMs)
{
    if (!mutex) return false;
    TickType_t ticks = (timeoutMs == 0xFFFFFFFFU) ? portMAX_DELAY : pdMS_TO_TICKS(timeoutMs);
    return (xSemaphoreTake((SemaphoreHandle_t)mutex, ticks) == pdTRUE);
}

void Osal_MutexGive(Osal_MutexHandle mutex)
{
    if (mutex) xSemaphoreGive((SemaphoreHandle_t)mutex);
}

/*---------- Timer (via FreeRTOS software timer) ----------*/
static void timer_callback(TimerHandle_t xTimer)
{
    /* FreeRTOS timer callback signature matches Osal_TimerCallback */
}

Osal_TimerHandle Osal_TimerCreate(const char* name, uint32_t periodMs,
                                  bool autoReload, void* context,
                                  Osal_TimerCallback callback)
{
    (void)context;
    (void)callback;
    TickType_t period = pdMS_TO_TICKS(periodMs);
    UBaseType_t reload = autoReload ? pdTRUE : pdFALSE;
    return (Osal_TimerHandle)xTimerCreate(name, period, reload, NULL, timer_callback);
}

void Osal_TimerDelete(Osal_TimerHandle timer)
{
    if (timer) xTimerDelete((TimerHandle_t)timer, portMAX_DELAY);
}

bool Osal_TimerStart(Osal_TimerHandle timer, uint32_t timeoutMs)
{
    (void)timeoutMs;
    if (!timer) return false;
    return (xTimerStart((TimerHandle_t)timer, portMAX_DELAY) == pdPASS);
}

bool Osal_TimerStop(Osal_TimerHandle timer, uint32_t timeoutMs)
{
    (void)timeoutMs;
    if (!timer) return false;
    return (xTimerStop((TimerHandle_t)timer, portMAX_DELAY) == pdPASS);
}

bool Osal_TimerReset(Osal_TimerHandle timer, uint32_t timeoutMs)
{
    if (!timer) return false;
    return (xTimerReset((TimerHandle_t)timer, portMAX_DELAY) == pdPASS);
}

/*---------- Tick ----------*/
uint32_t Osal_GetTickMs(void)
{
    return (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
}

#endif /* USE_FREERTOS */
#endif /* USE_OSAL */
