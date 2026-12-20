#ifndef __H7_BOARD_H
#define __H7_BOARD_H

#include "stm32h7xx_hal.h"
#include "main.h"
#include <stdint.h>

#include "h7_framework_peri_config.h"

#include "bsp_gpio.h"
#include "bsp_uart.h"
#include "bsp_flash.h"
#include "bsp_iwdg.h"
#include "bsp_tim.h"
#include "bsp_rtc.h"
#include "bsp_lcd.h"

void h7_gpio_clk_enable(void *port);
void h7_gpio_init_table(const bsp_gpio_cfg_t *table, uint32_t count);

extern UART_HandleTypeDef huart1;
extern DMA_HandleTypeDef  hdma_usart1_rx;
#if PRODUCT_PERI_GPS_EN
extern UART_HandleTypeDef huart3;
extern DMA_HandleTypeDef  hdma_usart3_rx;
#endif
extern SPI_HandleTypeDef  hspi1;
extern SPI_HandleTypeDef  hspi2;
extern TIM_HandleTypeDef  htim7;

#endif /* __H7_BOARD_H */
