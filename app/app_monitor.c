/**
 * @file app_monitor.c
 * @brief 看门狗监控任务：收集各任务心跳，全部存活才喂狗
 *
 * 多任务喂狗策略：只有所有已注册心跳都在翻转才喂狗。
 * 某个任务卡死 -> 心跳不再变化 -> 停止喂狗 -> 2s 后 IWDG 复位。
 */
#include "app_monitor.h"
#include "bsp_device.h"
#include "bsp_init.h"
#include "xlog.h"
#include "osal.h"
#include <stddef.h>

#define TAG "MON"
#define MONITOR_MAX_TASKS   8

static volatile uint32_t *s_hb[MONITOR_MAX_TASKS];
static uint32_t           s_hb_last[MONITOR_MAX_TASKS];
static uint32_t           s_hb_count = 0;

int32_t app_monitor_register(volatile uint32_t *heartbeat)
{
  if (s_hb_count >= MONITOR_MAX_TASKS)
  {
    /* 槽位满：该任务将不被监控，必须显式记录，否则静默脱离看门狗保护 */
    BSP_RECORD_ERROR("monitor: task slots full (%d), register failed", MONITOR_MAX_TASKS);
    return -1;
  }
  s_hb[s_hb_count++] = heartbeat;
  return 0;
}

static void monitor_task(void *arg)
{
  (void)arg;

  while (1)
  {
    osal_delay_ms(500);

    int all_alive = 1;
    for (uint32_t i = 0; i < s_hb_count; i++)
    {
      uint32_t now = *s_hb[i];
      if (now == s_hb_last[i])
      {
        all_alive = 0;
        XLOGE(TAG, "task %lu stuck! hb stuck at %lu",
              (unsigned long)i, (unsigned long)now);
      }
      s_hb_last[i] = now;
    }

    if (all_alive)
    {
      bsp_device_write("iwdg", 0, NULL, 0);   /* 喂狗：写即"报平安" */
    }
    /* 否则不再喂狗，等待 IWDG 复位 */
  }
}

/* 自动初始化（level 4 APP）：显式 open 启动看门狗 + 创建监控任务
 * init/open 分离的意义：硬件 init 在上电时自动完成，但"开始使用"
 * 的时机由应用自己决定——看门狗必须等应用全部就绪后才能开，
 * 否则启动阶段的任何延迟都会触发误复位。 */
static int app_monitor_init(void)
{
  bsp_device_open("iwdg");
  osal_task_create("monitor", monitor_task, NULL, 512, 4);
  return 0;
}
BSP_APP_INIT(app_monitor_init);
