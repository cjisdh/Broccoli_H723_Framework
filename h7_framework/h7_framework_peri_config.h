#ifndef __H7_FRAMEWORK_PERI_CONFIG_H
#define __H7_FRAMEWORK_PERI_CONFIG_H

/**
 * 本产品外设配置：使能开关 + 参数
 *
 * 开关为 0 时：对应 bsp 设备不注册（bsp_device_find 找不到，上层调用
 * 返回 -1 静默降级），平台层对应的开机初始化也不执行。
 * 注意：uart 是调试口（printf/xlog/回显都依赖它），不参与开关。
 */

#define PRODUCT_PERI_LED_EN     1
#define PRODUCT_PERI_KEY_EN     1
#define PRODUCT_PERI_FLASH_EN   1
#define PRODUCT_PERI_TIM_EN     1
#define PRODUCT_PERI_IWDG_EN    1

/* ---- 参数 ---- */
#define PRODUCT_UART_BAUD       115200   /* 调试串口波特率（stm32h7/h7_uart.c 使用） */
#define PRODUCT_TIM_DEFAULT_HZ  1000     /* TIM 设备 open 的默认频率（bsp/bsp_tim.c 使用） */

#endif /* __H7_FRAMEWORK_PERI_CONFIG_H */
