#ifndef __H7_BOARD_H
#define __H7_BOARD_H

#include "stm32h7xx_hal.h"
#include "main.h"          /* Error_Handler 等 Core 公共声明 */
#include <stdint.h>

/**
 * STM32H723 平台层总头文件
 *
 * 本目录（stm32h7/）是所有"和这颗芯片/这块板子强相关"的代码：
 * HAL 句柄、DMA 通道、SPI 时序等；引脚分配在 h7_framework/h7_framework_gpio_config.h。
 *
 * ops 契约类型在各设备头 bsp_xxx.h 的尾部（只依赖 <stdint.h>，不含
 * HAL 类型），本文件 include 它们给平台内部使用；bsp 设备文件只
 * include 各自设备头和 h7_framework_gpio_config.h，不 include 本文件——换平台
 * 只动 stm32h7/ 目录。
 *
 * 允许 include 本文件的：stm32h7/ 内部文件、Core 里的中断代码。
 */

/* ---- ops 契约（类型 + 平台实例声明，来自各设备头） ---- */
#include "bsp_gpio.h"
#include "bsp_uart.h"
#include "bsp_flash.h"
#include "bsp_iwdg.h"
#include "bsp_tim.h"
#include "bsp_rtc.h"

/* ---- 平台内部工具：各驱动 init 共用 ---- */
void h7_gpio_clk_enable(void *port);   /* 按端口使能 GPIO 时钟（AHB4） */

/* 表驱动批量初始化：按产品层引脚表逐项配置（时钟使能 + 属性 + 默认电平） */
void h7_gpio_init_table(const bsp_gpio_cfg_t *table, uint32_t count);

/* ---- HAL 句柄：平台驱动（h7_uart/h7_flash）和中断（stm32h7xx_it.c）直接访问 ---- */

extern UART_HandleTypeDef huart1;
extern DMA_HandleTypeDef  hdma_usart1_rx;
extern SPI_HandleTypeDef  hspi1;
extern TIM_HandleTypeDef  htim7;

#endif /* __H7_BOARD_H */
