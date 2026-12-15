/**
 * @file h7_rtc.c
 * @brief RTC 实时时钟：日历时间读写
 *
 * 时钟源由产品层 PRODUCT_RTC_USE_LSE 选择：
 *   0 = LSI（~32kHz，片内，无需外部晶振，精度差，约 ±2%）
 *   1 = LSE（32.768kHz 外部晶振，需板载焊接，精度高）
 * 分频：LSI 32000/128/250 = 1Hz；LSE 32768/128/256 = 1Hz
 *
 * 备用域供电时 RTC 跨复位保持走时；HAL_RTC_Init 只重配分频，
 * 不清时间寄存器，所以每次上电 init 不会丢时间。
 */
#include "h7_board.h"
#include "bsp_init.h"
#include "h7_framework_peri_config.h"

#if PRODUCT_PERI_RTC_EN

static RTC_HandleTypeDef hrtc;

/* HAL 年份是 0~99，对外接口是完整年份（如 2026） */
#define RTC_YEAR_BASE   2000

static int32_t h7_rtc_get(bsp_rtc_time_t *t)
{
  RTC_TimeTypeDef sTime = {0};
  RTC_DateTypeDef sDate = {0};

  /* 必须先读时间再读日期：读完日期才解锁影子寄存器，否则可能读到撕裂值 */
  if (HAL_RTC_GetTime(&hrtc, &sTime, RTC_FORMAT_BIN) != HAL_OK) return -1;
  if (HAL_RTC_GetDate(&hrtc, &sDate, RTC_FORMAT_BIN) != HAL_OK) return -1;

  t->year   = (uint16_t)(sDate.Year + RTC_YEAR_BASE);
  t->month  = sDate.Month;
  t->day    = sDate.Date;
  t->hour   = sTime.Hours;
  t->minute = sTime.Minutes;
  t->second = sTime.Seconds;
  return 0;
}

static int32_t h7_rtc_set(const bsp_rtc_time_t *t)
{
  RTC_TimeTypeDef sTime = {0};
  RTC_DateTypeDef sDate = {0};

  if (t->year < RTC_YEAR_BASE || t->month < 1 || t->month > 12 ||
      t->day < 1 || t->day > 31 || t->hour > 23 || t->minute > 59 || t->second > 59)
  {
    return -1;
  }

  sTime.Hours   = t->hour;
  sTime.Minutes = t->minute;
  sTime.Seconds = t->second;
  if (HAL_RTC_SetTime(&hrtc, &sTime, RTC_FORMAT_BIN) != HAL_OK) return -1;

  sDate.Year    = (uint8_t)(t->year - RTC_YEAR_BASE);
  sDate.Month   = t->month;
  sDate.Date    = t->day;
  sDate.WeekDay = RTC_WEEKDAY_MONDAY;   /* 星期不维护，固定占位 */
  if (HAL_RTC_SetDate(&hrtc, &sDate, RTC_FORMAT_BIN) != HAL_OK) return -1;
  return 0;
}

const bsp_rtc_ops_t h7_rtc_ops = {
  .get = h7_rtc_get,
  .set = h7_rtc_set,
};

/* ---- 开机自动初始化（level 2 DEVICE） ----
 * 只配置时钟源和分频，RTC 常驻运行，无需 open。 */
static int h7_rtc_init(void)
{
  RCC_OscInitTypeDef       osc = {0};
  RCC_PeriphCLKInitTypeDef per = {0};

  /* H7 的 PWR 接口常开时钟（无 __HAL_RCC_PWR_CLK_ENABLE），
   * 只需解锁备份域写保护才能访问 RTC */
  HAL_PWR_EnableBkUpAccess();

#if PRODUCT_RTC_USE_LSE
  osc.OscillatorType = RCC_OSCILLATORTYPE_LSE;
  osc.LSEState       = RCC_LSE_ON;
#else
  osc.OscillatorType = RCC_OSCILLATORTYPE_LSI;
  osc.LSIState       = RCC_LSI_ON;
#endif
  osc.PLL.PLLState = RCC_PLL_NONE;   /* 不动 PLL，只配 RTC 时钟源 */
  if (HAL_RCC_OscConfig(&osc) != HAL_OK)
  {
    Error_Handler();
  }

  per.PeriphClockSelection = RCC_PERIPHCLK_RTC;
#if PRODUCT_RTC_USE_LSE
  per.RTCClockSelection = RCC_RTCCLKSOURCE_LSE;
#else
  per.RTCClockSelection = RCC_RTCCLKSOURCE_LSI;
#endif
  if (HAL_RCCEx_PeriphCLKConfig(&per) != HAL_OK)
  {
    Error_Handler();
  }
  __HAL_RCC_RTC_ENABLE();

  hrtc.Instance = RTC;
  hrtc.Init.HourFormat     = RTC_HOURFORMAT_24;
  hrtc.Init.OutPut         = RTC_OUTPUT_DISABLE;
  hrtc.Init.OutPutPolarity = RTC_OUTPUT_POLARITY_HIGH;
  hrtc.Init.OutPutType     = RTC_OUTPUT_TYPE_OPENDRAIN;
#if PRODUCT_RTC_USE_LSE
  hrtc.Init.AsynchPrediv   = 127;    /* 32768 / 128 / 256 = 1Hz */
  hrtc.Init.SynchPrediv    = 255;
#else
  hrtc.Init.AsynchPrediv   = 127;    /* ~32000 / 128 / 250 = 1Hz */
  hrtc.Init.SynchPrediv    = 249;
#endif
  if (HAL_RTC_Init(&hrtc) != HAL_OK)
  {
    Error_Handler();
  }
  return 0;
}
BSP_DEVICE_INIT(h7_rtc_init);

#endif /* PRODUCT_PERI_RTC_EN */
