/**
 * @file app_comm.c
 * @brief 通信任务：串口/按键数据经 mini_bus 分发；含调试命令 'f'（故意触发异常）
 */
#include "app_monitor.h"
#include "bsp_device.h"
#include "bsp_rtc.h"     /* RTC 同步命令 */
#include "bsp_init.h"
#include "mini_bus.h"
#include "xlog.h"
#include "osal.h"
#include <stddef.h>

#define TAG "COMM"

static volatile uint32_t hb_comm = 0;

/* 串口命令 'T'：同步 RTC 时间，格式 T + 14 位数字（yyyymmddHHMMSS）
 * 例：T20261215174000 = 2026-12-15 17:40:00
 * 数字解析在 bsp_rtc_parse（bsp 层纯函数），这里只做命令路由和日志 */
static int rtc_sync_by_cmd(const uint8_t *p, uint16_t len)
{
  bsp_rtc_time_t t;

  if (len < 15 || p[0] != 'T')
  {
    return 0;   /* 不是本命令 */
  }
  if (bsp_rtc_parse(&t, (const char *)(p + 1), (uint16_t)(len - 1)) != 0)
  {
    XLOGW(TAG, "rtc sync: bad format, want T + 14 digits (yyyymmddHHMMSS)");
    return 1;
  }
  if (bsp_device_control("rtc", RTC_CTRL_SET_TIME, &t) == 0)
  {
    XLOGI(TAG, "rtc synced: %04u-%02u-%02u %02u:%02u:%02u",
          t.year, t.month, t.day, t.hour, t.minute, t.second);
  }
  else
  {
    XLOGW(TAG, "rtc sync rejected: time out of range");
  }
  return 1;
}

/* 串口命令 't'：打印当前 RTC 时间 */
static int rtc_show_by_cmd(const uint8_t *p, uint16_t len)
{
  bsp_rtc_time_t t;

  if (len < 1 || len > 3 || p[0] != 't')
  {
    return 0;
  }
  if (bsp_device_read("rtc", 0, &t, sizeof(t)) > 0)
  {
    XLOGI(TAG, "rtc now: %04u-%02u-%02u %02u:%02u:%02u",
          t.year, t.month, t.day, t.hour, t.minute, t.second);
  }
  else
  {
    XLOGW(TAG, "rtc not available");
  }
  return 1;
}

/* ---- mini_bus 订阅者 ---- */

static void on_uart_rx(bus_topic_t topic, const void *data, uint16_t len)
{
  (void)topic;
  const uint8_t *p = (const uint8_t *)data;

  bsp_device_write("uart", 0, p, len);   /* 简单回显 */

  if (rtc_sync_by_cmd(p, len)) return;   /* 'T' 同步 RTC */
  if (rtc_show_by_cmd(p, len)) return;   /* 't' 查看 RTC */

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
  bsp_device_open("uart");  /* open = 使能接收（硬件配置见 h7_uart.c） */
  bus_subscribe(BUS_TOPIC_UART_RX, on_uart_rx);
  bus_subscribe(BUS_TOPIC_KEY, on_key);
  app_monitor_register(&hb_comm);
  osal_task_create("comm", comm_task, NULL, 1024, 3);
  return 0;
}
BSP_APP_INIT(app_comm_init);
