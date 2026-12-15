#ifndef __BSP_GPIO_H
#define __BSP_GPIO_H

#include <stdint.h>

/**
 * GPIO 平台 ops 契约（只依赖 <stdint.h>，不含 HAL 类型）
 *
 * 通用 GPIO 没有对应设备（led/key 各自持有引脚、直接用本接口），
 * 所以本头只有契约，没有 bsp_gpio.c。
 *
 * 引脚属性（模式/上下拉/速度/AF/默认电平）全部由产品层
 * h7_framework_gpio_config.h 的引脚表（X 宏）描述；本层只定义数据结构，
 * 驱动按表初始化，新增引脚只改表，不改驱动。
 *
 * port 是平台私有端口标识（本工程为 GPIOx_BASE 基址，以 uintptr_t 传递）。
 */

/* 引脚模式 */
typedef enum {
  BSP_GPIO_INPUT = 0,     /* 普通输入 */
  BSP_GPIO_OUT_PP,        /* 推挽输出 */
  BSP_GPIO_AF_PP,         /* 复用推挽 */
} bsp_gpio_mode_e;

/* 上下拉 */
typedef enum {
  BSP_GPIO_PULL_NONE = 0,
  BSP_GPIO_PULL_UP,
  BSP_GPIO_PULL_DOWN,
} bsp_gpio_pull_e;

/* 驱动速度（slew rate） */
typedef enum {
  BSP_GPIO_SPEED_LOW = 0,
  BSP_GPIO_SPEED_MEDIUM,
  BSP_GPIO_SPEED_HIGH,
  BSP_GPIO_SPEED_VERY_HIGH,
} bsp_gpio_speed_e;

/* 一个引脚的完整属性：产品层表的一项 */
typedef struct {
  uintptr_t port;        /* 端口基址（本工程为 GPIOx_BASE） */
  uint16_t pin;
  uint8_t  mode;         /* bsp_gpio_mode_e */
  uint8_t  pull;         /* bsp_gpio_pull_e */
  uint8_t  speed;        /* bsp_gpio_speed_e */
  uint8_t  init_level;   /* 输出默认电平：0/1（输出模式有效） */
  uint8_t  active_level; /* 有效电平：0=低有效（按键按下/片选选中），1=高有效（LED 点亮） */
  uint32_t alternate;    /* AF 编号（BSP_GPIO_AF_PP 模式有效） */
} bsp_gpio_cfg_t;

typedef struct {
  void    (*init)(const bsp_gpio_cfg_t *cfg);          /* 时钟使能 + 按属性初始化 */
  void    (*write)(const bsp_gpio_cfg_t *cfg, uint8_t level);
  uint8_t (*read)(const bsp_gpio_cfg_t *cfg);
  void    (*toggle)(const bsp_gpio_cfg_t *cfg);
} bsp_gpio_ops_t;

/* 平台实例：stm32h7/h7_gpio.c 提供 */
extern const bsp_gpio_ops_t h7_gpio_ops;

#endif /* __BSP_GPIO_H */
