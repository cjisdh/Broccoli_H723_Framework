#ifndef __H7_FRAMEWORK_BOARD_CONFIG_H
#define __H7_FRAMEWORK_BOARD_CONFIG_H

/* 产品身份（CmBacktrace 打印用） */
#define PRODUCT_NAME        "MiniH723_Framework"
#define PRODUCT_HW_VERSION  "hw1.0"
#define PRODUCT_FW_VERSION  "v0.4.0"

/* 平台头（提供 GPIOx_BASE / GPIO_PIN_x / GPIO_AFx 宏）。换芯片改这里。 */
#include "stm32h7xx_hal.h"
#include "h7_framework_peri_config.h"

#endif /* __H7_FRAMEWORK_BOARD_CONFIG_H */
