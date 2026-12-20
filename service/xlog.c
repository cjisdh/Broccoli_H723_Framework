#include "xlog.h"
#include "bsp_device.h"
#include "bsp_rtc.h"     /* 日志头的 RTC 时间 */
#include "bsp_init.h"
#include "osal.h"
#include <stdio.h>
#include <stdarg.h>

static const char *const s_lvl_str[] = { "ERROR", "WARN ", "INFO ", "DEBUG" };

/* 统一日志头：[系统 tick ms] [RTC 时间] [级别]
 * RTC 未就绪/未使能时显示 [rtc n/a]，不影响日志输出 */
static int log_prefix(char *buf, uint32_t size, uint8_t lvl)
{
  unsigned long tick = (unsigned long)osal_tick_get();
  const char *lvl_str = s_lvl_str[lvl & 0x03];
  bsp_rtc_time_t t;

  if (bsp_device_read("rtc", 0, &t, sizeof(t)) > 0)
  {
    return snprintf(buf, size, "[%8lu] [%04u-%02u-%02u %02u:%02u:%02u] [%s] ",
                    tick, t.year, t.month, t.day, t.hour, t.minute, t.second, lvl_str);
  }
  return snprintf(buf, size, "[%8lu] [rtc n/a] [%s] ", tick, lvl_str);
}

/* 收尾：追加换行，从调试串口发出 */
static void log_send(char *buf, int n, uint32_t size)
{
  if (n > (int)size - 3) n = (int)size - 3;
  buf[n++] = '\r';
  buf[n++] = '\n';
  bsp_device_write("uart1", 0, (const uint8_t *)buf, (uint32_t)n);
}

int xlog_init(void)
{
  xlog_print(XLOG_LVL_INFO, "XLOG", "log system ready");
  return 0;
}

void xlog_print(uint8_t lvl, const char *tag, const char *fmt, ...)
{
  char buf[200];
  int n;

  n  = log_prefix(buf, sizeof(buf), lvl);
  n += snprintf(buf + n, sizeof(buf) - n, "%s: ", tag);

  va_list args;
  va_start(args, fmt);
  n += vsnprintf(buf + n, sizeof(buf) - n, fmt, args);
  va_end(args);

  log_send(buf, n, sizeof(buf));
}

/* 框架运行记录（接口在 bsp_device.h）：与业务日志共用前缀和通道，无标签字段 */
void bsp_record_log(uint8_t lvl, const char *fmt, ...)
{
  char buf[200];
  int n;

  n = log_prefix(buf, sizeof(buf), lvl);

  va_list args;
  va_start(args, fmt);
  n += vsnprintf(buf + n, sizeof(buf) - n, fmt, args);
  va_end(args);

  log_send(buf, n, sizeof(buf));
}

/* ---- 自动初始化（level 3 SERVICE）：依赖设备层（level 2）已就绪 ---- */
BSP_SERVICE_INIT(xlog_init);
