#ifndef __FREERTOS_CONFIG_H
#define __FREERTOS_CONFIG_H

/**
 * FreeRTOS V10.3.1 配置 —— STM32H723 @ 550MHz
 *
 * 要点:
 *  - SysTick 归 FreeRTOS 独占使用，HAL 的 1ms 时基改由 TIM6 提供
 *    （见 Core/Src/stm32h7xx_hal_timebase_tim.c）
 *  - SVC/PendSV 由内核移植层接管（下面两个宏完成向量映射）
 *  - 中断优先级: 0~4 高于 FreeRTOS 管理范围，不能调 FromISR API；
 *    5~15 可以调 FromISR API（本工程 UART/DMA 中断优先级为 5）
 */

/* 向量映射：让内核接管 SVC/PendSV（SysTick 在 stm32h7xx_it.c 里手动转发） */
#define vPortSVCHandler    SVC_Handler
#define xPortPendSVHandler PendSV_Handler

#define configUSE_PREEMPTION                     1
#define configUSE_IDLE_HOOK                      0
#define configUSE_TICK_HOOK                      0
#define configCPU_CLOCK_HZ                       (550000000UL)
#define configTICK_RATE_HZ                       ((TickType_t)1000)
#define configMAX_PRIORITIES                     7
#define configMINIMAL_STACK_SIZE                 ((uint16_t)128)
#define configMAX_TASK_NAME_LEN                  16
#define configUSE_16_BIT_TICKS                   0
#define configIDLE_SHOULD_YIELD                  1
#define configUSE_MUTEXES                        1
#define configUSE_RECURSIVE_MUTEXES              1
#define configUSE_COUNTING_SEMAPHORES            1
#define configQUEUE_REGISTRY_SIZE                8
#define configUSE_PORT_OPTIMISED_TASK_SELECTION  0

/* 堆：heap_4，放在 DTCM（默认 RAM 区） */
#define configTOTAL_HEAP_SIZE                    ((size_t)(48 * 1024))
#define configSUPPORT_DYNAMIC_ALLOCATION         1
#define configSUPPORT_STATIC_ALLOCATION          0

/* 软件定时器 */
#define configUSE_TIMERS                         1
#define configTIMER_TASK_PRIORITY                6
#define configTIMER_QUEUE_LENGTH                 10
#define configTIMER_TASK_STACK_DEPTH             256

/* 调试辅助 */
#define configCHECK_FOR_STACK_OVERFLOW           2
#define configRECORD_STACK_HIGH_ADDRESS          1
#define configUSE_MALLOC_FAILED_HOOK             1
#define configUSE_TRACE_FACILITY                 1

/* API 裁剪 */
#define INCLUDE_vTaskPrioritySet                 1
#define INCLUDE_uxTaskPriorityGet                1
#define INCLUDE_vTaskDelete                      1
#define INCLUDE_vTaskSuspend                     1
#define INCLUDE_vTaskDelayUntil                  1
#define INCLUDE_vTaskDelay                       1
#define INCLUDE_xTaskGetSchedulerState           1
#define INCLUDE_xTaskGetCurrentTaskHandle        1
#define INCLUDE_uxTaskGetStackHighWaterMark      1

/* 中断优先级分组（H723 为 4 位优先级） */
#ifdef __NVIC_PRIO_BITS
  #define configPRIO_BITS  __NVIC_PRIO_BITS
#else
  #define configPRIO_BITS  4
#endif

#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY         15
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY    5
#define configKERNEL_INTERRUPT_PRIORITY \
        (configLIBRARY_LOWEST_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))
#define configMAX_SYSCALL_INTERRUPT_PRIORITY \
        (configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))

#define configASSERT(x)  if ((x) == 0) { taskDISABLE_INTERRUPTS(); for (;;) {} }

#endif /* __FREERTOS_CONFIG_H */
