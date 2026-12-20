#include "app_monitor.h"
#include "bsp_device.h"
#include "bsp_init.h"
#include "bsp_rtc.h"
#include "h7_framework_peri_config.h"
#include "msgbus.h"
#include "nmea.h"
#include "xlog.h"
#include "osal.h"

#define TAG          "GPS"
#define GPS_POLL_MS  200

/* RTC 对时策略：
 *   首次定位有效后立刻对时；之后每 SYNC_INTERVAL_MS 对一次（防 RTC 漂移）。
 *   NMEA 时间是 UTC，直接写入 RTC，调用方按需换算本地时区。 */
#define RTC_SYNC_INTERVAL_MS  3600000UL   /* 每小时对一次 */

static volatile uint32_t s_hb_gps = 0;

static int32_t gps_handler(const msgbus_msg_t *msg)
{
  (void)msg;
  return -1;
}

/* RTC 对时：用 nmea_data_t 里的 UTC 时间写 RTC，返回 1 表示成功对时 */
static int rtc_sync_from_gps(const nmea_data_t *d)
{
  bsp_rtc_time_t t;

  if (!d->fix_valid || d->year < 2020)
  {
    return 0;   /* 时间无效（year<2020 说明 RMC 还没收到日期字段） */
  }

  t.year   = d->year;
  t.month  = d->month;
  t.day    = d->day;
  t.hour   = d->hour;
  t.minute = d->minute;
  t.second = d->second;

  if (bsp_device_control("rtc", RTC_CTRL_SET_TIME, &t) == 0)
  {
    XLOGI(TAG, "rtc synced from GPS: %04u-%02u-%02u %02u:%02u:%02u UTC",
          t.year, t.month, t.day, t.hour, t.minute, t.second);
    return 1;
  }
  XLOGW(TAG, "rtc sync failed");
  return 0;
}

static void gps_task(void *arg)
{
  static uint8_t buf[PRODUCT_GPS_UART_RX_RB_SIZE];

  uint32_t last_report  = osal_tick_get();
  uint32_t last_rtc_sync = 0;
  uint8_t  rtc_synced_once = 0;   /* 首次对时标志 */
  (void)arg;

  while (1)
  {
    uint32_t t0 = osal_tick_get();

    /* 把 uart3 积压的原始字节喂给解析器 */
    int32_t n = bsp_device_read("uart3", 0, buf, sizeof(buf));
    for (int32_t i = 0; i < n; i++)
    {
      nmea_feed(buf[i]);
    }

    /* 每秒上报一次状态并处理业务 */
    if ((t0 - last_report) >= 1000)
    {
      nmea_data_t d;
      nmea_get(&d);

      if (d.fix_valid)
      {
        /* ---- 日志：定位状态 ---- */
        XLOGI(TAG,
              "%04u-%02u-%02u %02u:%02u:%02u UTC  "
              "lat %ld°%ld.%06ld'  lon %ld°%ld.%06ld'  "
              "alt %ldm  spd %lu mm/s  sat %u  q%u",
              d.year, d.month, d.day,
              d.hour, d.minute, d.second,
              (long)d.lat.deg,
              (long)(d.lat.min_e6 / 1000000),
              (long)(d.lat.min_e6 % 1000000),
              (long)d.lon.deg,
              (long)(d.lon.min_e6 / 1000000),
              (long)(d.lon.min_e6 % 1000000),
              (long)(d.alt_mm / 1000),
              (unsigned long)d.speed_mm_s,
              d.sat_count, d.fix_quality);

        /* ---- RTC 对时：首次立刻对，之后按间隔 ---- */
        int need_sync = !rtc_synced_once ||
                        (t0 - last_rtc_sync) >= RTC_SYNC_INTERVAL_MS;
        if (need_sync && rtc_sync_from_gps(&d))
        {
          rtc_synced_once = 1;
          last_rtc_sync   = t0;
        }

        /* ---- 总线广播位置快照（20 字节紧凑格式） ---- */
        uint8_t  payload[20];
        int32_t  lat_deg = d.lat.deg,  lat_min = d.lat.min_e6;
        int32_t  lon_deg = d.lon.deg,  lon_min = d.lon.min_e6;
        int32_t  alt_mm  = d.alt_mm;

        payload[0]  = (uint8_t)(lat_deg & 0xFF);
        payload[1]  = (uint8_t)(lat_deg >> 8);
        payload[2]  = (uint8_t)(lat_deg >> 16);
        payload[3]  = (uint8_t)(lat_deg >> 24);
        payload[4]  = (uint8_t)(lat_min & 0xFF);
        payload[5]  = (uint8_t)(lat_min >> 8);
        payload[6]  = (uint8_t)(lat_min >> 16);
        payload[7]  = (uint8_t)(lat_min >> 24);
        payload[8]  = (uint8_t)(lon_deg & 0xFF);
        payload[9]  = (uint8_t)(lon_deg >> 8);
        payload[10] = (uint8_t)(lon_deg >> 16);
        payload[11] = (uint8_t)(lon_deg >> 24);
        payload[12] = (uint8_t)(lon_min & 0xFF);
        payload[13] = (uint8_t)(lon_min >> 8);
        payload[14] = (uint8_t)(lon_min >> 16);
        payload[15] = (uint8_t)(lon_min >> 24);
        payload[16] = (uint8_t)(alt_mm  & 0xFF);
        payload[17] = (uint8_t)(alt_mm  >> 8);
        payload[18] = (uint8_t)(alt_mm  >> 16);
        payload[19] = (uint8_t)(alt_mm  >> 24);

        msgbus_post(MSGBUS_EP_GPS, MSGBUS_EP_COMM, MSGBUS_CMD_DATA,
                    payload, sizeof(payload));
      }
      else
      {
        /* 搜星中：每秒打一条，方便判断模块是否在工作 */
        XLOGI(TAG, "searching... sats %u  bad_lines %lu  good_lines %lu",
              d.sat_count,
              (unsigned long)d.bad_lines,
              (unsigned long)d.good_lines);
      }

      last_report = t0;
    }

    s_hb_gps++;

    uint32_t elapsed = osal_tick_get() - t0;
    if (elapsed < GPS_POLL_MS)
    {
      osal_delay_ms(GPS_POLL_MS - elapsed);
    }
  }
}

static int app_gps_init(void)
{
  bsp_device_open("uart3");
  msgbus_register(MSGBUS_EP_GPS, gps_handler);
  app_monitor_register(&s_hb_gps);
  osal_task_create("gps", gps_task, NULL, 1024, 3);
  return 0;
}
BSP_APP_INIT(app_gps_init);
