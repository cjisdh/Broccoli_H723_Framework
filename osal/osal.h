#ifndef __OSAL_H
#define __OSAL_H

#include <stdint.h>

/**
 * OS 抽象层（OSAL）
 *
 * 上层（service/app）只调用 osal_xxx，不直接碰 HAL 或 RTOS API。
 * 当前使用【FreeRTOS 后端】（osal_freertos.c）。
 * 如需退回裸机，编译 osal_bare.c 替换即可（裸机后端只支持
 * tick / 延时 / 临界区，任务/信号量/队列不可用），上层接口不变。
 */

typedef void *osal_task_t;
typedef void *osal_sem_t;
typedef void *osal_mutex_t;
typedef void *osal_queue_t;

#define OSAL_WAIT_FOREVER   0xFFFFFFFFUL

typedef void (*osal_task_fn)(void *arg);

/* ---- 内核 ---- */
void     osal_init(void);
int32_t  osal_kernel_start(void);             /* 启动调度器，正常不返回 */
uint32_t osal_tick_get(void);                 /* 系统节拍，单位 ms（调度器启动前后均可用） */
void     osal_delay_ms(uint32_t ms);          /* 任务级延时（调度器未启动时退化为阻塞等待） */
void     osal_critical_enter(void);
void     osal_critical_exit(void);
int32_t  osal_in_isr(void);                     /* 是否处于中断/异常上下文（含 HardFault） */

/* ---- 任务 ---- */
osal_task_t osal_task_create(const char *name, osal_task_fn entry, void *arg,
                             uint32_t stack_bytes, uint32_t prio);

/* ---- 信号量（二值/计数） ---- */
osal_sem_t osal_sem_create(uint32_t init_count, uint32_t max_count);
int32_t    osal_sem_take(osal_sem_t sem, uint32_t timeout_ms);   /* 0=成功 */
int32_t    osal_sem_give(osal_sem_t sem);
int32_t    osal_sem_give_isr(osal_sem_t sem);                    /* 中断中释放 */

/* ---- 互斥量（带优先级继承） ---- */
osal_mutex_t osal_mutex_create(void);
int32_t      osal_mutex_lock(osal_mutex_t mutex, uint32_t timeout_ms);
int32_t      osal_mutex_unlock(osal_mutex_t mutex);

/* ---- 消息队列 ---- */
osal_queue_t osal_queue_create(uint32_t msg_size, uint32_t depth);
int32_t      osal_queue_send(osal_queue_t q, const void *msg, uint32_t timeout_ms);
int32_t      osal_queue_send_isr(osal_queue_t q, const void *msg);   /* 中断中发送（不等待） */
int32_t      osal_queue_recv(osal_queue_t q, void *msg, uint32_t timeout_ms);

#endif
