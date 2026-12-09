/**
 * @file app_led.c
 * @brief 心跳灯任务：500ms 翻转 LED，并向 monitor 注册心跳
 */
#include "app_monitor.h"
#include "bsp_device.h"
#include "bsp_led.h"
#include "bsp_init.h"
#include "osal.h"
#include <stddef.h>

static volatile uint32_t hb_led = 0;

static void led_task(void *arg)
{
  (void)arg;
  while (1)
  {
    bsp_device_control("led", LED_CTRL_TOGGLE, NULL);
    hb_led++;
    osal_delay_ms(500);
  }
}

/* 自动初始化（level 4 APP）：open 点亮 LED + 注册心跳 + 创建任务 */
static int app_led_init(void)
{
  bsp_device_open("led");   /* open = 点亮（心跳任务里再翻转） */
  app_monitor_register(&hb_led);
  osal_task_create("led", led_task, NULL, 512, 2);
  return 0;
}
BSP_APP_INIT(app_led_init);
