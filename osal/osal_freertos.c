/**
 * @file osal_freertos.c
 * @brief OSAL 的 FreeRTOS 后端实现（V10.3.1）
 */
#include "osal.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "queue.h"
#include "stm32h7xx_hal.h"

/* ---- 内核 ---- */

void osal_init(void)
{
  /* FreeRTOS 无需额外初始化，内核对象按需创建 */
}

int32_t osal_kernel_start(void)
{
  vTaskStartScheduler();
  return -1;   /* 正常不会走到这里；走到说明堆不够创建空闲任务 */
}

uint32_t osal_tick_get(void)
{
  if (xTaskGetSchedulerState() == taskSCHEDULER_NOT_STARTED)
  {
    return HAL_GetTick();   /* 调度器未启动时退化为 HAL 时基（TIM6） */
  }
  return (uint32_t)xTaskGetTickCount() * (1000UL / configTICK_RATE_HZ);
}

void osal_delay_ms(uint32_t ms)
{
  if (xTaskGetSchedulerState() == taskSCHEDULER_NOT_STARTED)
  {
    HAL_Delay(ms);
    return;
  }
  vTaskDelay(pdMS_TO_TICKS(ms));
}

void osal_critical_enter(void)
{
  taskENTER_CRITICAL();
}

void osal_critical_exit(void)
{
  taskEXIT_CRITICAL();
}

int32_t osal_in_isr(void)
{
  return (int32_t)xPortIsInsideInterrupt();
}

/* ---- 任务 ---- */

osal_task_t osal_task_create(const char *name, osal_task_fn entry, void *arg,
                             uint32_t stack_bytes, uint32_t prio)
{
  TaskHandle_t handle = NULL;
  /* FreeRTOS 栈深度单位是字（4 字节） */
  if (xTaskCreate(entry, name, (uint16_t)(stack_bytes / 4), arg,
                  prio, &handle) != pdPASS)
  {
    return NULL;
  }
  return (osal_task_t)handle;
}

/* ---- 信号量 ---- */

osal_sem_t osal_sem_create(uint32_t init_count, uint32_t max_count)
{
  if (max_count == 1)
  {
    SemaphoreHandle_t sem = xSemaphoreCreateBinary();
    if (sem != NULL && init_count > 0)
    {
      xSemaphoreGive(sem);
    }
    return (osal_sem_t)sem;
  }
  return (osal_sem_t)xSemaphoreCreateCounting(max_count, init_count);
}

int32_t osal_sem_take(osal_sem_t sem, uint32_t timeout_ms)
{
  TickType_t ticks = (timeout_ms == OSAL_WAIT_FOREVER) ? portMAX_DELAY
                                                       : pdMS_TO_TICKS(timeout_ms);
  return (xSemaphoreTake((SemaphoreHandle_t)sem, ticks) == pdTRUE) ? 0 : -1;
}

int32_t osal_sem_give(osal_sem_t sem)
{
  return (xSemaphoreGive((SemaphoreHandle_t)sem) == pdTRUE) ? 0 : -1;
}

int32_t osal_sem_give_isr(osal_sem_t sem)
{
  BaseType_t higher_prio_woken = pdFALSE;
  int32_t ret = (xSemaphoreGiveFromISR((SemaphoreHandle_t)sem,
                                       &higher_prio_woken) == pdTRUE) ? 0 : -1;
  portYIELD_FROM_ISR(higher_prio_woken);
  return ret;
}

/* ---- 互斥量 ---- */

osal_mutex_t osal_mutex_create(void)
{
  return (osal_mutex_t)xSemaphoreCreateMutex();
}

int32_t osal_mutex_lock(osal_mutex_t mutex, uint32_t timeout_ms)
{
  TickType_t ticks = (timeout_ms == OSAL_WAIT_FOREVER) ? portMAX_DELAY
                                                       : pdMS_TO_TICKS(timeout_ms);
  return (xSemaphoreTake((SemaphoreHandle_t)mutex, ticks) == pdTRUE) ? 0 : -1;
}

int32_t osal_mutex_unlock(osal_mutex_t mutex)
{
  return (xSemaphoreGive((SemaphoreHandle_t)mutex) == pdTRUE) ? 0 : -1;
}

/* ---- 消息队列 ---- */

osal_queue_t osal_queue_create(uint32_t msg_size, uint32_t depth)
{
  return (osal_queue_t)xQueueCreate(depth, msg_size);
}

int32_t osal_queue_send(osal_queue_t q, const void *msg, uint32_t timeout_ms)
{
  TickType_t ticks = (timeout_ms == OSAL_WAIT_FOREVER) ? portMAX_DELAY
                                                       : pdMS_TO_TICKS(timeout_ms);
  return (xQueueSend((QueueHandle_t)q, msg, ticks) == pdTRUE) ? 0 : -1;
}

int32_t osal_queue_send_isr(osal_queue_t q, const void *msg)
{
  BaseType_t higher_woken = pdFALSE;
  BaseType_t ret = xQueueSendFromISR((QueueHandle_t)q, msg, &higher_woken);
  portYIELD_FROM_ISR(higher_woken);
  return (ret == pdTRUE) ? 0 : -1;
}

int32_t osal_queue_recv(osal_queue_t q, void *msg, uint32_t timeout_ms)
{
  TickType_t ticks = (timeout_ms == OSAL_WAIT_FOREVER) ? portMAX_DELAY
                                                       : pdMS_TO_TICKS(timeout_ms);
  return (xQueueReceive((QueueHandle_t)q, msg, ticks) == pdTRUE) ? 0 : -1;
}
