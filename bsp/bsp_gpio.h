#ifndef __BSP_GPIO_H
#define __BSP_GPIO_H

#include <stdint.h>

/**
 * GPIO 平台 ops 契约（只依赖 <stdint.h>，不含 HAL 类型）
 *
 * 通用 GPIO 没有对应设备（led/key 各自持有引脚、直接用本接口），
 * 所以本头只有契约，没有 bsp_gpio.c。
 *
 * port 是平台私有句柄（本工程为 GPIO_TypeDef*，以 void* 传递），
 * pin 是 16 位引脚掩码。
 */
typedef struct {
  void    (*init_output)(void *port, uint16_t pin);   /* 推挽输出 + 时钟使能 */
  void    (*init_input)(void *port, uint16_t pin);    /* 上拉输入 + 时钟使能 */
  void    (*write)(void *port, uint16_t pin, uint8_t level);
  uint8_t (*read)(void *port, uint16_t pin);
  void    (*toggle)(void *port, uint16_t pin);
} bsp_gpio_ops_t;

/* 平台实例：stm32h7/h7_gpio.c 提供 */
extern const bsp_gpio_ops_t h7_gpio_ops;

#endif /* __BSP_GPIO_H */
