#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

#define configUSE_PREEMPTION                     1
#define configUSE_TIME_SLICING                    1
#define configTICK_RATE_HZ                       1000
#define configUSE_16_BIT_TICKS                   0
#define configMAX_PRIORITIES                     4
#define configMINIMAL_STACK_SIZE                 256
#define configMAX_TASK_NAME_LEN                  16
#define configIDLE_SHOULD_YIELD                   1

/* All tasks use static memory; no RTOS heap is needed. */
#define configSUPPORT_DYNAMIC_ALLOCATION         0
#define configUSE_MUTEXES                        0
#define configUSE_RECURSIVE_MUTEXES               0
#define configUSE_COUNTING_SEMAPHORES             0
#define configQUEUE_REGISTRY_SIZE                0
#define configUSE_TASK_NOTIFICATIONS             1
/* Pico SDK synchronization defers ISR event-group updates to this task. */
#define configUSE_TIMERS                         1
#define configTIMER_TASK_PRIORITY                2
#define configTIMER_QUEUE_LENGTH                 10
#define configTIMER_TASK_STACK_DEPTH             256
#define configUSE_IDLE_HOOK                      0
#define configUSE_TICK_HOOK                      0
#define configCHECK_FOR_STACK_OVERFLOW           2
#define configUSE_MALLOC_FAILED_HOOK             0

/* Run the scheduler only on core 0 of the RP2040. */
#define configNUMBER_OF_CORES                    1
#define configTICK_CORE                          0
#define configUSE_CORE_AFFINITY                  0
#define configSUPPORT_PICO_SYNC_INTEROP          1
#define configSUPPORT_PICO_TIME_INTEROP          1

#define INCLUDE_vTaskDelayUntil                  1
#define INCLUDE_vTaskDelay                       1
#define INCLUDE_vTaskSuspend                     1
#define INCLUDE_xTimerPendFunctionCall           1

#define configASSERT(condition) \
    do { \
        if (!(condition)) { \
            panic("FreeRTOS assertion failed: %s:%d", __FILE__, __LINE__); \
        } \
    } while (0)

#endif
