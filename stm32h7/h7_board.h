#ifndef __H7_BOARD_H
#define __H7_BOARD_H

#include "stm32h7xx_hal.h"
#include "main.h"          /* Error_Handler 等 Core 公共声明 */
#include <stdint.h>

/**
 * STM32H723 平台层总头文件
 *
 * 本目录（stm32h7/）是所有"和这颗芯片/这块板子强相关"的代码：
 * GPIO 引脚分配、HAL 句柄、DMA 通道、SPI 时序等。
 * 每类芯片外设一张 ops 表，由 bsp/ 下的设备文件映射到统一设备框架
 * （open/close/read/write/control）并链接期注册。
 * LED/按键这类 GPIO 外设不在平台层单独建驱动：bsp 层直接基于
 * 通用 GPIO ops（h7_gpio_ops）实现，引脚定义在各自 bsp 文件里。
 *
 * 上层（app/service）不感知本层，只通过 bsp_device API 访问硬件。
 * 允许 include 本文件的：stm32h7/ 内部文件、bsp/ 设备文件、
 * Core 里的 MSP/中断代码。
 */

/* ---- 平台 ops 类型（bsp 设备层按这些接口做映射） ---- */

/* RX 事件回调：收到原始数据时上抛（由 bsp 设备层注册） */
typedef void (*uart_rx_cb_t)(const uint8_t *data, uint32_t len);

typedef struct {
  void    (*rx_start)(void);  /* 使能接收（DMA + 空闲中断） */
  void    (*rx_stop)(void);   /* 停止接收 */
  void    (*write)(const uint8_t *buf, uint32_t len);
  void    (*set_rx_callback)(uart_rx_cb_t cb);  /* 注册 RX 事件回调 */
} bsp_uart_ops_t;

typedef struct {
  uint32_t (*read_id)(void);
  int32_t  (*read)(uint32_t addr, uint8_t *buf, uint32_t len);
} bsp_flash_ops_t;

typedef struct {
  void (*start)(void);   /* 启动看门狗（一旦启动无法关闭） */
  void (*feed)(void);
} bsp_iwdg_ops_t;

typedef struct {
  void    (*init_output)(void *port, uint16_t pin);   /* 推挽输出 + 时钟使能 */
  void    (*init_input)(void *port, uint16_t pin);    /* 上拉输入 + 时钟使能 */
  void    (*write)(void *port, uint16_t pin, uint8_t level);
  uint8_t (*read)(void *port, uint16_t pin);
  void    (*toggle)(void *port, uint16_t pin);
} bsp_gpio_ops_t;

typedef void (*tim_cb_t)(void);

typedef struct {
  void (*start)(uint32_t hz);      /* 按频率启动周期中断 */
  void (*stop)(void);
  void (*set_hz)(uint32_t hz);     /* 运行中改频率 */
  void (*set_callback)(tim_cb_t cb);  /* 注册周期中断回调 */
  uint32_t (*ticks)(void);         /* 返回已流逝的周期数 */
} bsp_tim_ops_t;

/* ---- HAL 句柄：MSP（stm32h7xx_hal_msp.c）和中断（stm32h7xx_it.c）直接访问 ---- */

extern UART_HandleTypeDef huart1;
extern DMA_HandleTypeDef  hdma_usart1_rx;
extern SPI_HandleTypeDef  hspi1;
extern TIM_HandleTypeDef  htim7;

/* ---- 平台 ops 实例，由 bsp/ 各设备文件绑定注册 ---- */

extern const bsp_uart_ops_t  h7_uart_ops;
extern const bsp_flash_ops_t h7_flash_ops;
extern const bsp_iwdg_ops_t  h7_iwdg_ops;
extern const bsp_gpio_ops_t  h7_gpio_ops;
extern const bsp_tim_ops_t   h7_tim_ops;

#endif /* __H7_BOARD_H */
