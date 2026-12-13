#ifndef __H7_FRAMEWORK_GPIO_CONFIG_H
#define __H7_FRAMEWORK_GPIO_CONFIG_H

#include "h7_framework_board_config.h"   /* 平台头（GPIOx/GPIO_PIN_x/GPIO_AFx 宏）经此引入 */

/**
 * 本产品引脚表：本产品用到的全部 IO，按硬件资源命名。
 *
 * 命名规则：直接用外设实例名，不加中间层映射——
 * 用 UART1 就叫 UART1_TX_PIN，用 UART7 就叫 UART7_TX_PIN。
 *
 * 多产品/多实例：
 *   每个产品有自己的 product 目录（Keil include 路径切换），引脚不同只改本文件；
 *   复用引脚的时钟/AF/DMA/NVIC 收在各平台驱动的 init 函数里。
 *
 * 配置分工：
 *   裸 GPIO（LED/按键/Flash 片选）  由 h7_gpio ops / h7_flash 配置
 *   复用引脚（UART/SPI）            由平台驱动 init 配置（h7_uart/h7_flash）
 */

/* 板载 LED（PE3，高电平点亮）——裸 GPIO 输出 */
#define LED_GPIO_PORT    GPIOE
#define LED_GPIO_PIN     GPIO_PIN_3

/* 用户按键 K1（PC13，按下为低）——裸 GPIO 输入 */
#define KEY_GPIO_PORT    GPIOC
#define KEY_GPIO_PIN     GPIO_PIN_13

/* 调试串口 USART1（PA9=TX, PA10=RX）——复用引脚，h7_uart_init 配置 */
#define UART1_TX_PORT    GPIOA
#define UART1_TX_PIN     GPIO_PIN_9
#define UART1_RX_PORT    GPIOA
#define UART1_RX_PIN     GPIO_PIN_10
#define UART1_AF         GPIO_AF7_USART1

/* SPI1（PB3=SCK, PB4=MISO, PD7=MOSI）——复用引脚，h7_flash_init 配置 */
#define SPI1_SCK_PORT    GPIOB
#define SPI1_SCK_PIN     GPIO_PIN_3
#define SPI1_MISO_PORT   GPIOB
#define SPI1_MISO_PIN    GPIO_PIN_4
#define SPI1_MOSI_PORT   GPIOD
#define SPI1_MOSI_PIN    GPIO_PIN_7
#define SPI1_AF          GPIO_AF5_SPI1

/* SPI Flash 片选（PD6）——裸 GPIO 输出，由 h7_flash 软件控制 */
#define FLASH_CS_PORT    GPIOD
#define FLASH_CS_PIN     GPIO_PIN_6

#endif /* __H7_FRAMEWORK_GPIO_CONFIG_H */
