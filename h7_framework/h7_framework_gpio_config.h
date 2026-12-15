#ifndef __H7_FRAMEWORK_GPIO_CONFIG_H
#define __H7_FRAMEWORK_GPIO_CONFIG_H

#include "bsp_gpio.h"                      /* bsp_gpio_cfg_t：表项类型（纯契约，无 HAL 类型） */
#include "h7_framework_board_config.h"     /* 平台头（GPIOx_BASE/GPIO_PIN_x/GPIO_AFx 宏）经此引入 */

/**
 * 本产品引脚表（表驱动，X 宏）：本产品用到的全部 IO 集中在这一张表。
 * 产品层只有头文件：表的唯一实例由平台层 h7_gpio.c 展开本宏生成。
 *
 * 列含义：逻辑名 | 端口基址 | 引脚 | 模式 | 上下拉 | 速度 | 默认电平 | 有效电平 | 复用号
 *   base  端口基址 GPIOx_BASE
 *   lvl   输出引脚的默认电平（LED 默认灭、Flash 片选默认拉高），非输出填 0
 *   act   有效电平：0=低有效（按键按下/片选选中），1=高有效（LED 点亮）；
 *         换板改极性只改这一列，驱动不变
 *   af    仅复用引脚（UART/SPI）有效，裸 GPIO 填 0
 *
 * 用法：
 *   批量初始化（同组引脚必须连续排列）
 *     h7_gpio_init_table(BOARD_UART1_PINS, BOARD_UART1_PIN_COUNT);
 *   单引脚操作（BOARD_xxx_PIN 是表项指针）
 *     h7_gpio_ops.write(BOARD_LED_PIN, 1);
 *
 * 多产品/多实例：每个产品有自己的 product 目录，引脚不同只改本文件，
 * Keil include 路径指向新目录即可，其余代码不动。
 * 注意：X 宏行尾续行符后不能有空格。
 */
#define BOARD_GPIO_TABLE(X) \
  X(BOARD_PIN_LED,       GPIOE_BASE, GPIO_PIN_3,  BSP_GPIO_OUT_PP, BSP_GPIO_PULL_NONE, BSP_GPIO_SPEED_LOW,       0, 1, 0               ) \
  X(BOARD_PIN_KEY,       GPIOC_BASE, GPIO_PIN_13, BSP_GPIO_INPUT,  BSP_GPIO_PULL_UP,   BSP_GPIO_SPEED_LOW,       0, 0, 0               ) \
  X(BOARD_PIN_FLASH_CS,  GPIOD_BASE, GPIO_PIN_6,  BSP_GPIO_OUT_PP, BSP_GPIO_PULL_UP,   BSP_GPIO_SPEED_VERY_HIGH, 1, 0, 0               ) \
  X(BOARD_PIN_UART1_TX,  GPIOA_BASE, GPIO_PIN_9,  BSP_GPIO_AF_PP,  BSP_GPIO_PULL_UP,   BSP_GPIO_SPEED_LOW,       0, 0, GPIO_AF7_USART1 ) \
  X(BOARD_PIN_UART1_RX,  GPIOA_BASE, GPIO_PIN_10, BSP_GPIO_AF_PP,  BSP_GPIO_PULL_UP,   BSP_GPIO_SPEED_LOW,       0, 0, GPIO_AF7_USART1 ) \
  X(BOARD_PIN_SPI1_SCK,  GPIOB_BASE, GPIO_PIN_3,  BSP_GPIO_AF_PP,  BSP_GPIO_PULL_NONE, BSP_GPIO_SPEED_VERY_HIGH, 0, 0, GPIO_AF5_SPI1   ) \
  X(BOARD_PIN_SPI1_MISO, GPIOB_BASE, GPIO_PIN_4,  BSP_GPIO_AF_PP,  BSP_GPIO_PULL_NONE, BSP_GPIO_SPEED_VERY_HIGH, 0, 0, GPIO_AF5_SPI1   ) \
  X(BOARD_PIN_SPI1_MOSI, GPIOD_BASE, GPIO_PIN_7,  BSP_GPIO_AF_PP,  BSP_GPIO_PULL_NONE, BSP_GPIO_SPEED_VERY_HIGH, 0, 0, GPIO_AF5_SPI1   )

/* 引脚逻辑 ID（由表自动展开）：与表项一一对应 */
typedef enum {
#define X(id, ...) id,
  BOARD_GPIO_TABLE(X)
#undef X
  BOARD_PIN_COUNT
} board_pin_id_t;

/* 表实例：平台层 h7_gpio.c 展开 BOARD_GPIO_TABLE 生成（全局唯一） */
extern const bsp_gpio_cfg_t g_board_pins[BOARD_PIN_COUNT];

/* 单引脚快捷指针：直接作 bsp_gpio_ops_t 各接口的 cfg 参数 */
#define BOARD_LED_PIN       (&g_board_pins[BOARD_PIN_LED])
#define BOARD_KEY_PIN       (&g_board_pins[BOARD_PIN_KEY])
#define BOARD_FLASH_CS_PIN  (&g_board_pins[BOARD_PIN_FLASH_CS])

/* 同组引脚连续排列，组首指针 + 组内数量（由枚举推导，加引脚自动更新） */
#define BOARD_UART1_PINS        (&g_board_pins[BOARD_PIN_UART1_TX])
#define BOARD_UART1_PIN_COUNT   (BOARD_PIN_UART1_RX - BOARD_PIN_UART1_TX + 1)
#define BOARD_SPI1_PINS         (&g_board_pins[BOARD_PIN_SPI1_SCK])
#define BOARD_SPI1_PIN_COUNT    (BOARD_PIN_SPI1_MOSI - BOARD_PIN_SPI1_SCK + 1)

#endif /* __H7_FRAMEWORK_GPIO_CONFIG_H */
