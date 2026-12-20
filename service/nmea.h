#ifndef __NMEA_H
#define __NMEA_H

#include <stdint.h>

/* NMEA 0183 解析器（ATGM336H-5N 默认输出）
 *
 * 用法：
 *   nmea_feed(byte) 逐字节喂，遇到完整一行自动解析并更新 nmea_data_t。
 *   nmea_get(&out)  取最新一次成功解析的结果（快照，线程安全由调用方保证）。
 *
 * 支持语句：RMC（时间+定位+速度）、GGA（定位质量+高度）。
 * 其余语句静默忽略。校验失败的行丢弃并计入 bad_lines。 */

/* 定位坐标：整数度 + 分（保留 6 位小数）×10^6，避免 float 精度损失 */
typedef struct {
  int32_t deg;       /* 整数度，含符号（南/西为负） */
  int32_t min_e6;    /* 分 × 1000000，范围 0~59999999 */
} nmea_coord_t;

typedef struct {
  /* --- 有效性 --- */
  uint8_t fix_valid;    /* 1 = 定位有效（RMC status=A，GGA fix≥1） */
  uint8_t fix_quality;  /* GGA fix quality: 0=无效 1=GPS 2=DGPS */
  uint8_t sat_count;    /* GGA 在用卫星数 */

  /* --- 坐标 --- */
  nmea_coord_t lat;     /* 纬度 */
  nmea_coord_t lon;     /* 经度 */

  /* --- 高度（来自 GGA，单位 mm） --- */
  int32_t alt_mm;

  /* --- 速度/航向（来自 RMC） --- */
  uint32_t speed_mm_s;  /* 对地速度，mm/s（1 节 = 514.44 mm/s） */
  uint16_t course_deg;  /* 航向，0~359 度 */

  /* --- UTC 时间（来自 RMC） --- */
  uint8_t hour;
  uint8_t minute;
  uint8_t second;
  uint8_t day;
  uint8_t month;
  uint16_t year;

  /* --- 统计 --- */
  uint32_t good_lines;  /* 成功解析的行数 */
  uint32_t bad_lines;   /* 校验失败或格式错误的行数 */
} nmea_data_t;

/* 逐字节喂入，内部完成行缓冲、校验、字段解析 */
void nmea_feed(uint8_t b);

/* 获取最新数据快照（调用方须保证与 nmea_feed 不并发，或在同一任务内调用） */
void nmea_get(nmea_data_t *out);

#endif /* __NMEA_H */
