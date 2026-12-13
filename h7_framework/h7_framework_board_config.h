#ifndef __H7_FRAMEWORK_BOARD_CONFIG_H
#define __H7_FRAMEWORK_BOARD_CONFIG_H

/**
 * 产品总配置（product 层）
 *
 * product 层职责：集中放"不同产品之间不一样"的配置，
 * bsp/（设备框架）与 stm32h7/（芯片驱动）不感知具体产品。
 *   h7_framework_board_config.h   产品身份 + 平台选择（本文件）
 *   h7_framework_gpio_config.h   本产品 GPIO 逻辑分配（哪个引脚是 LED/按键）
 *   h7_framework_peri_config.h   本产品外设使能开关与参数
 *
 * 本目录是全局配置，允许下层（bsp/、stm32h7/）直接 include。
 *
 * 新增产品：整个产品目录复制一份（如 fan/），
 * Keil include 路径指向新目录即可，其余代码不动。
 */

/* 产品身份（CmBacktrace 打印，现场出错时能确认是哪个产品哪个版本） */
#define PRODUCT_NAME        "MiniH723_Framework"
#define PRODUCT_HW_VERSION  "hw1.0"
#define PRODUCT_FW_VERSION  "v0.4.0"

/* 平台选择：换芯片改这一个 include（提供 GPIOx/GPIO_PIN_x/GPIO_AFx 宏） */
#include "stm32h7xx_hal.h"

/* 外设开关与参数 */
#include "h7_framework_peri_config.h"

#endif /* __H7_FRAMEWORK_BOARD_CONFIG_H */
