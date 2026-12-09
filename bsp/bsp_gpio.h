#ifndef __BSP_GPIO_H
#define __BSP_GPIO_H

#include "bsp_device.h"

/**
 * 引脚描述符：read/write 槽的 buf 参数载体
 * port 传 GPIO 端口指针（如 GPIOE），平台层负责转回 GPIO_TypeDef*
 * level：write 时写入电平；read 时读回填回这里
 */
typedef struct {
  void    *port;
  uint16_t pin;
  uint8_t  level;
} gpio_pin_t;

/**
 * GPIO 设备槽位语义：
 *   init/open/close  NULL（GPIO 是"原料型"设备，无全局初始化/使能阶段）
 *   write(buf)   buf = gpio_pin_t*，按 level 写电平
 *   read(buf)    buf = gpio_pin_t*，电平读回填入 level
 *   control()    配置类功能（不归读写槽的才放这里），cmd 如下：
 *
 * 用法示例：
 *   gpio_pin_t pin = { GPIOE, GPIO_PIN_5, 1 };
 *   bsp_device_write("gpio", 0, &pin, sizeof(pin));   // PE5 输出高
 *   bsp_device_read("gpio", 0, &pin, sizeof(pin));    // pin.level 读回
 */
typedef enum {
  GPIO_CTRL_INIT_OUTPUT = 0,   /* arg=gpio_pin_t*，初始化为推挽输出 */
  GPIO_CTRL_TOGGLE,            /* arg=gpio_pin_t*，翻转 */
} gpio_ctrl_e;

#endif /* __BSP_GPIO_H */
