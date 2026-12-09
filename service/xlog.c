#include "xlog.h"
#include "bsp_device.h"
#include "bsp_init.h"
#include "osal.h"
#include <stdio.h>
#include <stdarg.h>

static const char lvl_char[] = {'E', 'W', 'I', 'D'};

void xlog_init(void)
{
  xlog_print(XLOG_LVL_INFO, "XLOG", "log system ready");
}

void xlog_print(uint8_t lvl, const char *tag, const char *fmt, ...)
{
  char buf[160];
  int n;

  n = snprintf(buf, sizeof(buf), "[%8lu] %c/%s: ",
               (unsigned long)osal_tick_get(),
               lvl_char[lvl & 0x03], tag);

  va_list args;
  va_start(args, fmt);
  n += vsnprintf(buf + n, sizeof(buf) - n, fmt, args);
  va_end(args);

  if (n > (int)sizeof(buf) - 3) n = sizeof(buf) - 3;
  buf[n++] = '\r';
  buf[n++] = '\n';

  bsp_device_write("uart", 0, (const uint8_t *)buf, (uint32_t)n);
}

/* ---- 自动初始化（level 3 SERVICE）：依赖设备层（level 2）已就绪 ---- */
static int xlog_service_init(void)
{
  xlog_init();
  return 0;
}
BSP_SERVICE_INIT(xlog_service_init);
