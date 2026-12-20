/**
 * @file app_lcd.c
 * @brief GPS + RTC status display on 320x480 SPI LCD (ST7796).
 *
 * Refreshes every 1 second. Reads RTC for local time and nmea_get() for GPS.
 * Layout (portrait 320x480, 8x16 font, char advance 8px):
 *
 *   y=  0  h=24  dark-blue bar  : "RTC  2026-12-20  14:30:05"
 *   y= 24  h=24  black          : "GPS UTC  13:30:05" (or --:--:--)
 *   y= 48  h= 4  separator bar
 *   y= 52  h=24  black          : "Status: FIXED   Q:GPS  Sat:08"
 *   y= 76  h= 4  separator bar
 *   y= 80  h=20  black          : "Lat:  N31d12.345678'"
 *   y=100  h=20  black          : "Lon: E121d23.456789'"
 *   y=120  h=20  black          : "Alt:    52m"
 *   y=140  h= 4  separator bar
 *   y=144  h=20  black          : "Speed:   1.2 km/h"
 *   y=164  h=20  black          : "Course:  045 deg"
 *   y=184  h=20  black          : "Qual: GPS/DGPS/NONE"
 */

#include "bsp_device.h"
#include "bsp_lcd.h"
#include "bsp_rtc.h"
#include "bsp_init.h"
#include "nmea.h"
#include "osal.h"
#include "lcd_font.h"
#include "h7_framework_peri_config.h"
#include <stdio.h>

#if PRODUCT_PERI_LCD_EN && PRODUCT_PERI_GPS_EN

/* ---- Color palette ---- */
#define COL_BLACK       0x0000u
#define COL_WHITE       0xFFFFu
#define COL_GREEN       0x07E0u
#define COL_YELLOW      0xFFE0u
#define COL_GRAY        0x8410u
#define COL_DARK_BLUE   0x000Fu
#define COL_SEPARATOR   0x2104u

/* ---- Helpers ---- */

/** Fill a full-width horizontal band with a solid color. */
static void fill_band(uint16_t y, uint16_t h, uint16_t color)
{
  lcd_fill_t f = { 0, y, 319, (uint16_t)(y + h - 1), color };
  bsp_device_control("lcd", LCD_CTRL_FILL_RECT, &f);
}

/** Fill band then draw string starting at (x, y_text). */
static void draw_row(uint16_t y_band, uint16_t h_band, uint16_t bg,
                     uint16_t x_text, uint16_t y_text,
                     const char *s, uint16_t fg)
{
  fill_band(y_band, h_band, bg);
  lcd_draw_str(x_text, y_text, s, fg, bg);
}

/* ---- Display task ---- */

static char s_line[41];   /* 40 chars + NUL — fits one 320px row at 8px/char */

static void lcd_task(void *arg)
{
  (void)arg;

  /* One-time full black clear */
  fill_band(0, 480, COL_BLACK);

  while (1)
  {
    bsp_rtc_time_t rtc = {0};
    nmea_data_t    gps = {0};

    bsp_device_read("rtc", 0, &rtc, sizeof(rtc));
    nmea_get(&gps);

    /* ---- Row 0: RTC local time (dark-blue banner) ---- */
    snprintf(s_line, sizeof(s_line),
             "RTC  %04u-%02u-%02u  %02u:%02u:%02u",
             rtc.year, rtc.month, rtc.day,
             rtc.hour, rtc.minute, rtc.second);
    draw_row(0, 24, COL_DARK_BLUE, 4, 4, s_line, COL_WHITE);

    /* ---- Row 1: GPS UTC time ---- */
    if (gps.fix_valid && gps.year >= 2020)
    {
      snprintf(s_line, sizeof(s_line),
               "GPS UTC  %02u:%02u:%02u",
               gps.hour, gps.minute, gps.second);
      draw_row(24, 24, COL_BLACK, 4, 28, s_line, COL_WHITE);
    }
    else
    {
      draw_row(24, 24, COL_BLACK, 4, 28, "GPS UTC  --:--:--", COL_GRAY);
    }

    /* ---- Separator ---- */
    fill_band(48, 4, COL_SEPARATOR);

    /* ---- Row 2: fix status ---- */
    {
      const char *qual_str = (gps.fix_quality == 2) ? "DGPS" :
                             (gps.fix_quality == 1) ? "GPS"  : "NONE";
      if (gps.fix_valid)
      {
        snprintf(s_line, sizeof(s_line),
                 "Status: FIXED   Q:%-4s Sat:%02u",
                 qual_str, gps.sat_count);
        draw_row(52, 24, COL_BLACK, 4, 56, s_line, COL_GREEN);
      }
      else
      {
        snprintf(s_line, sizeof(s_line),
                 "Status: SEARCHING       Sat:%02u",
                 gps.sat_count);
        draw_row(52, 24, COL_BLACK, 4, 56, s_line, COL_YELLOW);
      }
    }

    /* ---- Separator ---- */
    fill_band(76, 4, COL_SEPARATOR);

    /* ---- GPS coordinate rows ---- */
    if (gps.fix_valid)
    {
      /* Latitude */
      int32_t lat_deg = gps.lat.deg;
      int32_t lat_min_int  = gps.lat.min_e6 / 1000000;
      int32_t lat_min_frac = gps.lat.min_e6 % 1000000;
      char    lat_ns = (lat_deg >= 0) ? 'N' : 'S';
      if (lat_deg < 0) lat_deg = -lat_deg;

      snprintf(s_line, sizeof(s_line),
               "Lat:  %c%ld\xf8%ld.%06ld'",
               lat_ns, (long)lat_deg,
               (long)lat_min_int, (long)lat_min_frac);
      draw_row(80, 20, COL_BLACK, 4, 82, s_line, COL_WHITE);

      /* Longitude */
      int32_t lon_deg = gps.lon.deg;
      int32_t lon_min_int  = gps.lon.min_e6 / 1000000;
      int32_t lon_min_frac = gps.lon.min_e6 % 1000000;
      char    lon_ew = (lon_deg >= 0) ? 'E' : 'W';
      if (lon_deg < 0) lon_deg = -lon_deg;

      snprintf(s_line, sizeof(s_line),
               "Lon: %c%ld\xf8%ld.%06ld'",
               lon_ew, (long)lon_deg,
               (long)lon_min_int, (long)lon_min_frac);
      draw_row(100, 20, COL_BLACK, 4, 102, s_line, COL_WHITE);

      /* Altitude */
      snprintf(s_line, sizeof(s_line),
               "Alt:    %ldm", (long)(gps.alt_mm / 1000));
      draw_row(120, 20, COL_BLACK, 4, 122, s_line, COL_WHITE);
    }
    else
    {
      draw_row( 80, 20, COL_BLACK, 4,  82, "Lat:  ---d--.------'", COL_GRAY);
      draw_row(100, 20, COL_BLACK, 4, 102, "Lon: ----d--.------'", COL_GRAY);
      draw_row(120, 20, COL_BLACK, 4, 122, "Alt:    ---m",         COL_GRAY);
    }

    /* ---- Separator ---- */
    fill_band(140, 4, COL_SEPARATOR);

    /* ---- Speed ---- */
    {
      /* speed_mm_s * 3.6 / 1000 = km/h; compute as (speed_mm_s * 36) / 10000 */
      uint32_t spd_x10 = gps.speed_mm_s * 36 / 10000;
      snprintf(s_line, sizeof(s_line),
               "Speed:   %lu.%lu km/h",
               (unsigned long)(spd_x10 / 10),
               (unsigned long)(spd_x10 % 10));
      draw_row(144, 20, COL_BLACK, 4, 146,
               s_line, gps.fix_valid ? COL_WHITE : COL_GRAY);
    }

    /* ---- Course ---- */
    snprintf(s_line, sizeof(s_line),
             "Course:  %03u deg", gps.course_deg);
    draw_row(164, 20, COL_BLACK, 4, 166,
             s_line, gps.fix_valid ? COL_WHITE : COL_GRAY);

    /* ---- Quality / sat count ---- */
    {
      const char *qual_str = (gps.fix_quality == 2) ? "DGPS" :
                             (gps.fix_quality == 1) ? "GPS"  : "NONE";
      snprintf(s_line, sizeof(s_line),
               "Sats:    %02u  Qual: %s",
               gps.sat_count, qual_str);
      draw_row(184, 20, COL_BLACK, 4, 186,
               s_line, gps.fix_valid ? COL_WHITE : COL_GRAY);
    }

    osal_delay_ms(1000);
  }
}

static int app_lcd_init(void)
{
  bsp_device_open("lcd");   /* backlight on */
  osal_task_create("lcd", lcd_task, NULL, 2048, 2);
  return 0;
}
BSP_APP_INIT(app_lcd_init);

#endif /* PRODUCT_PERI_LCD_EN && PRODUCT_PERI_GPS_EN */
