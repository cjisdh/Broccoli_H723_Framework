#ifndef __XLOG_H
#define __XLOG_H

#include <stdint.h>

/**
 * 轻量日志模块
 * 输出通道: 调试串口（后续可切换到 SEGGER RTT）
 * 格式: [时间戳ms] 级别/标签: 内容
 *
 * 用法:
 *   XLOGI("APP", "flash id = 0x%06X", id);
 * 编译期通过 XLOG_LEVEL 裁剪日志量。
 */

#define XLOG_LVL_ERROR   0
#define XLOG_LVL_WARN    1
#define XLOG_LVL_INFO    2
#define XLOG_LVL_DEBUG   3

#ifndef XLOG_LEVEL
#define XLOG_LEVEL   XLOG_LVL_DEBUG
#endif

void xlog_init(void);
void xlog_print(uint8_t lvl, const char *tag, const char *fmt, ...);

#define XLOGE(tag, fmt, ...) do { if (XLOG_LEVEL >= XLOG_LVL_ERROR) xlog_print(XLOG_LVL_ERROR, tag, fmt, ##__VA_ARGS__); } while (0)
#define XLOGW(tag, fmt, ...) do { if (XLOG_LEVEL >= XLOG_LVL_WARN)  xlog_print(XLOG_LVL_WARN,  tag, fmt, ##__VA_ARGS__); } while (0)
#define XLOGI(tag, fmt, ...) do { if (XLOG_LEVEL >= XLOG_LVL_INFO)  xlog_print(XLOG_LVL_INFO,  tag, fmt, ##__VA_ARGS__); } while (0)
#define XLOGD(tag, fmt, ...) do { if (XLOG_LEVEL >= XLOG_LVL_DEBUG) xlog_print(XLOG_LVL_DEBUG, tag, fmt, ##__VA_ARGS__); } while (0)

#endif
