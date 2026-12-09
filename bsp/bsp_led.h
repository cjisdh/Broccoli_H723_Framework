#ifndef __BSP_LED_H
#define __BSP_LED_H

#include "bsp_device.h"

/**
 * LED 槽位语义：
 *   init()  GPIO 初始化（开机自动执行）
 *   open()  点亮（使能）
 *   close() 熄灭（失能）
 *   write() 写电平（buf[0]: 1=点亮, 0=熄灭）
 *   control() 设备特有功能，cmd 如下：
 */

typedef enum {
  LED_CTRL_TOGGLE = 0,   /* 翻转 */
} led_ctrl_e;

#endif /* __BSP_LED_H */
