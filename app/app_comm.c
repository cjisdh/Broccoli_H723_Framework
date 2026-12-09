/**
 * @file app_comm.c
 * @brief 通信任务：串口/按键数据经 mini_bus 分发；含调试命令 'f'（故意触发异常）
 */
#include "app_monitor.h"
#include "bsp_device.h"
#include "bsp_init.h"
#include "mini_bus.h"
#include "xlog.h"
#include "osal.h"
#include <stddef.h>

#define TAG "COMM"

static volatile uint32_t hb_comm = 0;

/* ---- mini_bus 订阅者 ---- */

static void on_uart_rx(bus_topic_t topic, const void *data, uint16_t len)
{
  (void)topic;
  const uint8_t *p = (const uint8_t *)data;

  bsp_device_write("uart", 0, p, len);   /* 简单回显 */

  /* 调试命令: 'f' 故意触发异常，测试 CmBacktrace */
  if (len > 0 && p[0] == 'f')
  {
    XLOGW(TAG, "trigger fault on purpose...");
    osal_delay_ms(20);   /* 等日志发完 */
    *(volatile uint32_t *)0x60000000 = 0xDEAD;   /* 未使能的 FMC 地址 -> 总线异常 */
  }
}

static void on_key(bus_topic_t topic, const void *data, uint16_t len)
{
  (void)topic; (void)data; (void)len;
  XLOGI(TAG, "K1 pressed");
}

/* ---- 任务 ---- */

static void comm_task(void *arg)
{
  uint8_t buf[64];
  (void)arg;

  while (1)
  {
    if (bsp_device_read("key", 0, NULL, 0) == 1)
    {
      bus_publish(BUS_TOPIC_KEY, NULL, 0);
    }

    int32_t n = bsp_device_read("uart", 0, buf, sizeof(buf));
    if (n > 0)
    {
      bus_publish(BUS_TOPIC_UART_RX, buf, (uint16_t)n);
    }

    hb_comm++;
    osal_delay_ms(5);
  }
}

/* 自动初始化（level 4 APP）：open 使能串口接收 + 订阅主题 + 注册心跳 + 创建任务 */
static int app_comm_init(void)
{
  bsp_device_open("uart");  /* open = 使能接收（init 只配硬件，见 bsp_uart.c） */
  bus_subscribe(BUS_TOPIC_UART_RX, on_uart_rx);
  bus_subscribe(BUS_TOPIC_KEY, on_key);
  app_monitor_register(&hb_comm);
  osal_task_create("comm", comm_task, NULL, 1024, 3);
  return 0;
}
BSP_APP_INIT(app_comm_init);
