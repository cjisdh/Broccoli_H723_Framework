#ifndef __BSP_TIM_H
#define __BSP_TIM_H

#include "bsp_device.h"

/**
 * 定时器设备槽位语义：
 *   init()  硬件初始化（开机自动执行，不启动）
 *   open()  按默认频率启动周期中断（使能）
 *   close() 停止计数（失能）
 *   read()  返回已流逝的周期数（启动后累计）
 *   control() 配置类功能，cmd 如下：
 */

typedef enum {
  TIM_CTRL_SET_HZ = 0,    /* arg = uint32_t*，运行中改频率 */
  TIM_CTRL_SET_CALLBACK,  /* arg = void(*)(void)，注册周期中断回调 */
} tim_ctrl_e;

#endif /* __BSP_TIM_H */
