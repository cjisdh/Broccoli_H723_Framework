/**
 * @file app_comm.c
 * @brief 通信应用：控制台调试命令（裸字节）+ COMM 端点（总线消息本地消费）
 *
 * 数据通路：
 *   串口裸字节 -> UART 链路层（msgbus_link_uart）判定不属于任何帧
 *              -> 控制台回调 console_byte -> 调试命令（t/T/s/f）+ 回显
 *   串口协议帧 -> 链路层重组校验 -> 注入总线 -> 路由器分发
 *              -> dst 是本板 COMM -> comm_handler
 *   按键按下  -> comm_task 轮询 -> msgbus_post(KEY -> COMM) -> comm_handler
 */
#include "app_monitor.h"
#include "bsp_device.h"
#include "bsp_rtc.h"     /* RTC 同步命令 */
#include "bsp_init.h"
#include "msgbus.h"
#include "msgbus_link_uart.h"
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

  if (len < 1 || len > 3 || p[0] != 't')   /* 容忍结尾 \r\n */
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

/* ---- 控制台：链路层转来的裸字节，逐字节解析调试命令 ----
 * 'T' 是 15 字节命令（T + 14 位数字），需要跨字节累积；
 * 其余是单字节命令，收到即执行 */

#define CONSOLE_T_CMD_LEN  15   /* 'T' + 14 位数字 */

static uint8_t s_tbuf[CONSOLE_T_CMD_LEN];
static uint8_t s_tcnt = 0;

static void console_byte(uint8_t b)
{
  bsp_device_write("uart1", 0, &b, 1);   /* 回显（裸发，不走帧） */

  /* 'T' 命令累积中 */
  if (s_tcnt > 0)
  {
    if (b == '\r' || b == '\n')
    {
      s_tcnt = 0;   /* 提前回车：放弃本次输入 */
      return;
    }
    s_tbuf[s_tcnt++] = b;
    if (s_tcnt >= CONSOLE_T_CMD_LEN)
    {
      rtc_sync_by_cmd(s_tbuf, CONSOLE_T_CMD_LEN);
      s_tcnt = 0;
    }
    return;
  }

  switch (b)
  {
  case 'T':
    s_tbuf[0] = 'T';
    s_tcnt = 1;
    break;

  case 't':
    rtc_show_by_cmd(&b, 1);
    break;

  case 's':   /* 手动查总线 + 链路统计（不等 10s 周期上报） */
    msgbus_stats_report();
    msgbus_link_uart_stats();
    break;

  case 'f':   /* 故意触发异常，测试 CmBacktrace */
    XLOGW(TAG, "trigger fault on purpose...");
    osal_delay_ms(20);   /* 等日志发完 */
    *(volatile uint32_t *)0x60000000 = 0xDEAD;   /* 未使能的 FMC 地址 -> 总线异常 */
    break;

  default:
    break;
  }
}

/* ---- 总线端点 ---- */

/* COMM 端点：本地消费。按 cmd 分发（不认识的 cmd 返回 -1，总线统一上报） */
static int32_t comm_handler(const msgbus_msg_t *msg)
{
  switch (msg->cmd)
  {
  case MSGBUS_CMD_DATA:
    if (MSGBUS_ADDR_EP(msg->src) == MSGBUS_EP_KEY)
    {
      XLOGI(TAG, "K1 pressed");
      return 0;
    }
    /* 其它来源（含跨板）：打印来源地址和首字节，验证总线回路 */
    XLOGI(TAG, "rx from board 0x%02X ep %u, len %u",
          MSGBUS_ADDR_BOARD(msg->src), (unsigned)MSGBUS_ADDR_EP(msg->src), msg->len);
    return 0;

  default:
    return -1;   /* 未知 cmd：总线上报 "not handled" */
  }
}

/* ---- 采集任务：轮询按键，有事件就投进总线 ----
 * 串口接收已由 UART 链路层任务接管，这里不再读串口 */
static void comm_task(void *arg)
{
  (void)arg;

  while (1)
  {
    if (bsp_device_read("key", 0, NULL, 0) == 1)
    {
      msgbus_post(MSGBUS_EP_KEY, MSGBUS_EP_COMM, MSGBUS_CMD_DATA, NULL, 0);
    }
    hb_comm++;
    osal_delay_ms(5);
  }
}

/* 自动初始化（level 4 APP）：注册 COMM 端点 + 控制台回调 + 注册心跳 + 创建任务。
 * 串口 open（使能接收）和 UART 端点注册在链路层 init（level 3）里 */
static int app_comm_init(void)
{
  msgbus_register(MSGBUS_EP_COMM, comm_handler);
  msgbus_link_uart_set_console_cb(console_byte);
  app_monitor_register(&hb_comm);
  osal_task_create("comm", comm_task, NULL, 1024, 3);
  return 0;
}
BSP_APP_INIT(app_comm_init);
