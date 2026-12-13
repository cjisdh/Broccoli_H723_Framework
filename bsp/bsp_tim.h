#ifndef __BSP_TIM_H
#define __BSP_TIM_H

#include "bsp_device.h"

/**
 * 定时器设备槽位语义：
 *   open()  按默认频率启动周期中断（使能）
 *   close() 停止计数（失能）
 *   read()  返回已流逝的周期数（启动后累计）
 *   control() 配置类功能，cmd 如下：
 */

typedef enum {
  TIM_CTRL_SET_HZ = 0,    /* arg = uint32_t*，运行中改频率 */
  TIM_CTRL_SET_CALLBACK,  /* arg = void(*)(void)，注册周期中断回调 */
} tim_ctrl_e;

/* ---- 平台 ops 契约（只依赖 <stdint.h>，不含 HAL 类型） ----
 * 硬件初始化（计数器配置，不启动）由平台层自己注册进 initcall 表，
 * 不经过本接口；这里只有运行时操作。 */
typedef void (*tim_cb_t)(void);

typedef struct {
  void     (*start)(uint32_t hz);      /* 按频率启动周期中断 */
  void     (*stop)(void);
  void     (*set_hz)(uint32_t hz);     /* 运行中改频率 */
  void     (*set_callback)(tim_cb_t cb);  /* 注册周期中断回调 */
  uint32_t (*ticks)(void);             /* 返回已流逝的周期数 */
} bsp_tim_ops_t;

/* 平台实例：stm32h7/h7_tim.c 提供 */
extern const bsp_tim_ops_t h7_tim_ops;

#endif /* __BSP_TIM_H */
