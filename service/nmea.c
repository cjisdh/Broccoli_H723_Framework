#include "nmea.h"
#include "FreeRTOS.h"
#include "task.h"
#include <string.h>

#define NMEA_LINE_MAX   96   /* NMEA 单行最长 82 字节，留余量 */

static char       s_buf[NMEA_LINE_MAX];
static uint8_t    s_len;
static nmea_data_t s_data;

/* ---- 校验 ---- */

/* XOR 校验：$...*XX 中间所有字节的异或 */
static uint8_t nmea_checksum(const char *s, uint8_t len)
{
  uint8_t cs = 0;
  for (uint8_t i = 0; i < len; i++) cs ^= (uint8_t)s[i];
  return cs;
}

static uint8_t hex_val(char c)
{
  if (c >= '0' && c <= '9') return (uint8_t)(c - '0');
  if (c >= 'A' && c <= 'F') return (uint8_t)(c - 'A' + 10);
  if (c >= 'a' && c <= 'f') return (uint8_t)(c - 'a' + 10);
  return 0xFF;
}

/* 返回 1 = 校验通过；同时把 *body_len 设为 $ 和 * 之间的字节数 */
static int checksum_ok(const char *line, uint8_t total, uint8_t *body_len)
{
  /* 格式：$<body>*<HH>\r\n，line 不含 $ */
  for (uint8_t i = 0; i < total; i++)
  {
    if (line[i] == '*')
    {
      if (i + 2 >= total) return 0;
      uint8_t h = hex_val(line[i + 1]);
      uint8_t l = hex_val(line[i + 2]);
      if (h == 0xFF || l == 0xFF) return 0;
      uint8_t expected = (uint8_t)((h << 4) | l);
      *body_len = i;
      return nmea_checksum(line, i) == expected;
    }
  }
  return 0;   /* 没有 * */
}

/* ---- 字段切分 ---- */

/* 把 NMEA body（去掉句头 GPXXX,）的逗号分隔字段写入 fields[]；返回字段数 */
#define NMEA_FIELD_MAX  20

static uint8_t split_fields(char *body, uint8_t len,
                             char *fields[], uint8_t max_fields)
{
  uint8_t n = 0;
  fields[n++] = body;
  for (uint8_t i = 0; i < len && n < max_fields; i++)
  {
    if (body[i] == ',')
    {
      body[i] = '\0';
      fields[n++] = &body[i + 1];
    }
  }
  return n;
}

/* ---- 坐标解析（DDDMM.MMMMMM 格式） ---- */

/* ddmm.mmmm → nmea_coord_t（deg 带符号，min_e6 = 分×1000000） */
static void parse_coord(const char *val, char hemi, nmea_coord_t *out)
{
  /* val 示例："4807.038000"，hemi = 'N'/'S'/'E'/'W' */
  out->deg = 0; out->min_e6 = 0;
  if (val == NULL || val[0] == '\0') return;

  /* 找小数点，确定度数宽度 */
  uint8_t dot_pos = 0;
  while (val[dot_pos] && val[dot_pos] != '.') dot_pos++;
  if (dot_pos < 3) return;   /* 至少 DDDMM 或 DDMM */

  /* 度：小数点前两位是分，再往前是度 */
  uint8_t min_start = dot_pos - 2;
  int32_t deg = 0;
  for (uint8_t i = 0; i < min_start; i++)
  {
    if (val[i] < '0' || val[i] > '9') return;
    deg = deg * 10 + (val[i] - '0');
  }

  /* 分（整数部分） */
  int32_t min_int = 0;
  for (uint8_t i = min_start; i < dot_pos; i++)
  {
    min_int = min_int * 10 + (val[i] - '0');
  }

  /* 分（小数部分）→ 凑 6 位精度 */
  int32_t min_frac = 0;
  int8_t  frac_digits = 0;
  for (uint8_t i = dot_pos + 1; val[i] && frac_digits < 6; i++, frac_digits++)
  {
    min_frac = min_frac * 10 + (val[i] - '0');
  }
  while (frac_digits++ < 6) min_frac *= 10;

  out->deg    = (hemi == 'S' || hemi == 'W') ? -deg : deg;
  out->min_e6 = min_int * 1000000 + min_frac;
}

/* ---- 整数字段解析 ---- */

static int32_t parse_int(const char *s)
{
  if (!s || !*s) return 0;
  int32_t v = 0, sign = 1;
  if (*s == '-') { sign = -1; s++; }
  while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0');
  return v * sign;
}

/* 浮点字符串 → ×1000 整数（如 "022.4" → 22400） */
static int32_t parse_float_x1000(const char *s)
{
  if (!s || !*s) return 0;
  int32_t ip = 0, fp = 0, fdig = 0;
  int8_t  sign = 1;
  if (*s == '-') { sign = -1; s++; }
  while (*s >= '0' && *s <= '9') ip = ip * 10 + (*s++ - '0');
  if (*s == '.')
  {
    s++;
    while (*s >= '0' && *s <= '9' && fdig < 3)
    {
      fp = fp * 10 + (*s++ - '0');
      fdig++;
    }
    while (fdig++ < 3) fp *= 10;
  }
  return sign * (ip * 1000 + fp);
}

/* ---- RMC 解析 ---- */
/* $GxRMC,hhmmss.ss,A,llll.ll,a,yyyyy.yy,a,x.x,x.x,ddmmyy,,,*hh */
static void parse_rmc(char *body, uint8_t len)
{
  char   *f[NMEA_FIELD_MAX];
  uint8_t n = split_fields(body, len, f, NMEA_FIELD_MAX);
  if (n < 10) return;

  /* f[0]=GNRMC f[1]=hhmmss.ss f[2]=A/V f[3]=lat f[4]=N/S
     f[5]=lon f[6]=E/W f[7]=speed_knots f[8]=course f[9]=ddmmyy */

  s_data.fix_valid = (f[2][0] == 'A') ? 1 : 0;

  /* 时间 */
  if (f[1][0])
  {
    s_data.hour   = (uint8_t)((f[1][0]-'0')*10 + (f[1][1]-'0'));
    s_data.minute = (uint8_t)((f[1][2]-'0')*10 + (f[1][3]-'0'));
    s_data.second = (uint8_t)((f[1][4]-'0')*10 + (f[1][5]-'0'));
  }

  /* 日期 */
  if (f[9][0])
  {
    s_data.day   = (uint8_t)((f[9][0]-'0')*10 + (f[9][1]-'0'));
    s_data.month = (uint8_t)((f[9][2]-'0')*10 + (f[9][3]-'0'));
    uint8_t yr2  = (uint8_t)((f[9][4]-'0')*10 + (f[9][5]-'0'));
    s_data.year  = (uint16_t)(2000 + yr2);
  }

  /* 坐标 */
  parse_coord(f[3], f[4][0], &s_data.lat);
  parse_coord(f[5], f[6][0], &s_data.lon);

  /* 速度（节 → mm/s：1 节 = 514.44 mm/s，×1000 中间量避免浮点） */
  int32_t knots_x1000 = parse_float_x1000(f[7]);
  s_data.speed_mm_s = (uint32_t)((int64_t)knots_x1000 * 51444 / 100000);

  /* 航向 */
  s_data.course_deg = (uint16_t)(parse_float_x1000(f[8]) / 1000);
}

/* ---- GGA 解析 ---- */
/* $GxGGA,hhmmss.ss,llll.ll,a,yyyyy.yy,a,x,xx,x.x,x.x,M,...*hh */
static void parse_gga(char *body, uint8_t len)
{
  char   *f[NMEA_FIELD_MAX];
  uint8_t n = split_fields(body, len, f, NMEA_FIELD_MAX);
  if (n < 10) return;

  /* f[0]=GNGGA f[1]=time f[2]=lat f[3]=N/S f[4]=lon f[5]=E/W
     f[6]=fix_q f[7]=sats f[8]=hdop f[9]=alt f[10]=M */

  s_data.fix_quality = (uint8_t)parse_int(f[6]);
  s_data.sat_count   = (uint8_t)parse_int(f[7]);
  parse_coord(f[2], f[3][0], &s_data.lat);
  parse_coord(f[4], f[5][0], &s_data.lon);

  /* 高度（米 → mm） */
  int32_t alt_m_x1000 = parse_float_x1000(f[9]);
  s_data.alt_mm = alt_m_x1000;   /* 已经是 ×1000 = mm */
}

/* ---- 一行完整语句的入口 ---- */

/* line：$ 之后、\r 之前的内容（已确认校验通过），body_len 为 * 前的长度 */
static void parse_sentence(char *line, uint8_t body_len)
{
  /* 句头：GNRMC / GPRMC / GNRMC … 统一跳过前 2 字符（talker id），取类型 3 字符 */
  /* line 格式："GxRMC,..." 或 "GxGGA,..." */
  if (body_len < 6) return;

  /* 找第一个逗号，提取句子类型（忽略 talker id） */
  char  type[4] = {0};
  uint8_t comma = 0;
  while (comma < body_len && line[comma] != ',') comma++;
  if (comma < 3) return;
  type[0] = line[comma - 3];
  type[1] = line[comma - 2];
  type[2] = line[comma - 1];

  if (type[0]=='R' && type[1]=='M' && type[2]=='C')
    parse_rmc(line, body_len);
  else if (type[0]=='G' && type[1]=='G' && type[2]=='A')
    parse_gga(line, body_len);
  /* 其余语句（GSV、GSA、VTG 等）静默忽略 */

  s_data.good_lines++;
}

/* ---- 公开接口 ---- */

void nmea_feed(uint8_t b)
{
  if (b == '$')
  {
    /* 新行开始，重置缓冲（丢弃上一行未完成的内容） */
    s_len = 0;
    s_buf[s_len++] = (char)b;
    return;
  }

  if (s_len == 0) return;   /* $ 之前的字节直接丢弃 */

  if (b == '\n')
  {
    /* 行结束：s_buf[0]='$'，从 [1] 开始校验 */
    if (s_len < 5)
    {
      s_data.bad_lines++;
      s_len = 0;
      return;
    }
    uint8_t body_len = 0;
    if (checksum_ok(&s_buf[1], (uint8_t)(s_len - 1), &body_len))
    {
      s_buf[1 + body_len] = '\0';   /* 在 * 处截断，方便字符串处理 */
      parse_sentence(&s_buf[1], body_len);
    }
    else
    {
      s_data.bad_lines++;
    }
    s_len = 0;
    return;
  }

  if (b == '\r') return;   /* 忽略 \r，等 \n */

  if (s_len < NMEA_LINE_MAX - 1)
  {
    s_buf[s_len++] = (char)b;
  }
  else
  {
    /* 行太长：丢弃本行，等下一个 $ */
    s_data.bad_lines++;
    s_len = 0;
  }
}

void nmea_get(nmea_data_t *out)
{
  if (!out) return;
  taskENTER_CRITICAL();
  *out = s_data;
  taskEXIT_CRITICAL();
}
