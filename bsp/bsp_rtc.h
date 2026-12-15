#ifndef __BSP_RTC_H
#define __BSP_RTC_H

#include "bsp_device.h"

/**
 * RTC 设备语义：
 *   open/close  NULL（RTC 常驻运行，无需使能）
 *   read()      读当前日历时间：buf = bsp_rtc_time_t*，size >= sizeof(bsp_rtc_time_t)
 *   control(SET_TIME)  设置时间：arg = const bsp_rtc_time_t*
 *
 * 上电时间来源：备用域供电时 RTC 跨复位保持走时；断电重来则从
 * 默认时间开始，需要应用层设置（control）或从外部同步。
 */

/** 日历时间（纯二进制，不含 HAL 类型；year 是完整年份，如 2026） */
typedef struct {
  uint16_t year;     /* 完整年份，如 2026 */
  uint8_t  month;    /* 1~12 */
  uint8_t  day;      /* 1~31 */
  uint8_t  hour;     /* 0~23（24 小时制） */
  uint8_t  minute;   /* 0~59 */
  uint8_t  second;   /* 0~59 */
} bsp_rtc_time_t;

/** RTC 功能枚举（传给 bsp_device_control 的 cmd） */
typedef enum {
  RTC_CTRL_SET_TIME = 0,   /* arg = const bsp_rtc_time_t * */
} rtc_ctrl_e;

/* ---- 平台 ops 契约（只依赖 <stdint.h>，不含 HAL 类型） ----
 * 硬件初始化（时钟源/分频）由平台层自己注册进 initcall 表，
 * 不经过本接口；这里只有运行时操作。 */
typedef struct {
  int32_t (*get)(bsp_rtc_time_t *t);
  int32_t (*set)(const bsp_rtc_time_t *t);
} bsp_rtc_ops_t;

/* 平台实例：stm32h7/h7_rtc.c 提供 */
extern const bsp_rtc_ops_t h7_rtc_ops;

/**
 * 工具函数：14 位数字字符串（yyyymmddHHMMSS）解析为日历时间。
 * 纯数据转换，无 I/O；调用方负责输入来源（串口命令/配置文件等）。
 * @return 0 成功且范围有效；-1 格式错误或超出范围
 */
int32_t bsp_rtc_parse(bsp_rtc_time_t *t, const char *str, uint16_t len);

#endif /* __BSP_RTC_H */
