/**
 * @file bsp_rtc.c
 * @brief RTC 设备：read 读日历时间，control 设置时间
 *
 * RTC 是常驻外设：硬件初始化（时钟源/分频）在平台层开机完成，
 * 备用域供电时跨复位走时，无需 open。
 */
#include "bsp_rtc.h"    /* 含平台 ops 契约（实例绑定） */
#include "h7_framework_peri_config.h"

#if PRODUCT_PERI_RTC_EN

static const bsp_rtc_ops_t *rtc_ops(const bsp_device_t *dev)
{
  return (const bsp_rtc_ops_t *)dev->platform;
}

/* 14 位数字字符串（yyyymmddHHMMSS）-> 日历时间，纯解析无 I/O */
int32_t bsp_rtc_parse(bsp_rtc_time_t *t, const char *str, uint16_t len)
{
  const uint8_t *p = (const uint8_t *)str;

  if (t == NULL || str == NULL || len < 14)
  {
    return -1;
  }
  for (int i = 0; i < 14; i++)
  {
    if (p[i] < '0' || p[i] > '9')
    {
      return -1;
    }
  }

  t->year   = (uint16_t)((p[0]-'0')*1000 + (p[1]-'0')*100 + (p[2]-'0')*10 + (p[3]-'0'));
  t->month  = (uint8_t)((p[4]-'0')*10 + (p[5]-'0'));
  t->day    = (uint8_t)((p[6]-'0')*10 + (p[7]-'0'));
  t->hour   = (uint8_t)((p[8]-'0')*10 + (p[9]-'0'));
  t->minute = (uint8_t)((p[10]-'0')*10 + (p[11]-'0'));
  t->second = (uint8_t)((p[12]-'0')*10 + (p[13]-'0'));

  if (t->month < 1 || t->month > 12 || t->day < 1 || t->day > 31 ||
      t->hour > 23 || t->minute > 59 || t->second > 59)
  {
    return -1;
  }
  return 0;
}

static int32_t rtc_read(const bsp_device_t *dev, uint32_t pos, void *buf, uint32_t size)
{
  (void)pos;

  if (buf == NULL || size < sizeof(bsp_rtc_time_t))
  {
    return -1;
  }
  if (rtc_ops(dev)->get((bsp_rtc_time_t *)buf) != 0)
  {
    return -1;
  }
  return (int32_t)sizeof(bsp_rtc_time_t);
}

static int32_t rtc_control(const bsp_device_t *dev, uint32_t cmd, void *arg)
{
  switch ((rtc_ctrl_e)cmd)
  {
  case RTC_CTRL_SET_TIME:
    if (arg == NULL) return -1;
    return rtc_ops(dev)->set((const bsp_rtc_time_t *)arg);
  default:
    return -1;
  }
}

BSP_DEVICE_REGISTER(s_rtc_device) = {
  .name     = "rtc",
  .platform = &h7_rtc_ops,
  .open     = NULL,
  .close    = NULL,
  .read     = rtc_read,
  .write    = NULL,
  .control  = rtc_control,
};

#endif /* PRODUCT_PERI_RTC_EN */
