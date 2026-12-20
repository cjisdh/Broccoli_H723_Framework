#ifndef __H7_FRAMEWORK_PERI_CONFIG_H
#define __H7_FRAMEWORK_PERI_CONFIG_H

/* 外设开关（0 = bsp 设备不注册，平台层 init 不执行）
 * uart 是调试口，不受开关控制。 */
#ifndef PRODUCT_PERI_LED_EN
#define PRODUCT_PERI_LED_EN     1
#endif
#ifndef PRODUCT_PERI_KEY_EN
#define PRODUCT_PERI_KEY_EN     1
#endif
#ifndef PRODUCT_PERI_FLASH_EN
#define PRODUCT_PERI_FLASH_EN   1
#endif
#ifndef PRODUCT_PERI_TIM_EN
#define PRODUCT_PERI_TIM_EN     1
#endif
#ifndef PRODUCT_PERI_IWDG_EN
#define PRODUCT_PERI_IWDG_EN    1
#endif
#ifndef PRODUCT_PERI_RTC_EN
#define PRODUCT_PERI_RTC_EN     1
#endif
#ifndef PRODUCT_PERI_GPS_EN
#define PRODUCT_PERI_GPS_EN     1
#endif

/* 运行参数（可被 -D 或上层产品头覆盖） */
#ifndef PRODUCT_UART_BAUD
#define PRODUCT_UART_BAUD            115200
#endif
#ifndef PRODUCT_UART_RX_DMA_SIZE
#define PRODUCT_UART_RX_DMA_SIZE     512
#endif
#ifndef PRODUCT_UART_RX_RB_SIZE
#define PRODUCT_UART_RX_RB_SIZE      1024
#endif
#ifndef PRODUCT_GPS_UART_BAUD
#define PRODUCT_GPS_UART_BAUD        9600
#endif
#ifndef PRODUCT_GPS_UART_RX_DMA_SIZE
#define PRODUCT_GPS_UART_RX_DMA_SIZE 256
#endif
#ifndef PRODUCT_GPS_UART_RX_RB_SIZE
#define PRODUCT_GPS_UART_RX_RB_SIZE  1024
#endif
#ifndef PRODUCT_TIM_DEFAULT_HZ
#define PRODUCT_TIM_DEFAULT_HZ       1000
#endif
#ifndef PRODUCT_KEY_DEBOUNCE_MS
#define PRODUCT_KEY_DEBOUNCE_MS      20
#endif
#ifndef PRODUCT_RTC_USE_LSE
#define PRODUCT_RTC_USE_LSE          0    /* 0=LSI，1=LSE */
#endif

/* 中断优先级表（X 宏）：列 = 名称 | IRQn | 抢占优先级 | 子优先级
 * H723 使用 4 位优先级（0~15）。
 * FreeRTOS MAX_SYSCALL = 5：0~4 不可调用 FromISR API，5~15 可调用。
 * 新增中断 = 表里加一行，驱动引用自动展开的常量即可。 */
#define PRODUCT_IRQ_TABLE(X) \
  X(UART1,     USART1_IRQn,       5,  0) \
  X(UART1_DMA, DMA1_Stream0_IRQn, 5,  0) \
  X(UART3,     USART3_IRQn,       6,  0) \
  X(UART3_DMA, DMA1_Stream1_IRQn, 6,  0) \
  X(TIM7,      TIM7_IRQn,         5,  0) \
  X(HAL_TICK,  TIM6_DAC_IRQn,    15,  0)

#ifdef STM32H7xx_HAL_H
enum {
#define X(name, irqn, prio, sub) PRODUCT_IRQN_##name = irqn,
  PRODUCT_IRQ_TABLE(X)
#undef X
};
enum {
#define X(name, irqn, prio, sub) PRODUCT_IRQ_PRIO_##name = prio,
  PRODUCT_IRQ_TABLE(X)
#undef X
};
enum {
#define X(name, irqn, prio, sub) PRODUCT_IRQ_SUB_##name = sub,
  PRODUCT_IRQ_TABLE(X)
#undef X
};
#endif /* STM32H7xx_HAL_H */

#endif /* __H7_FRAMEWORK_PERI_CONFIG_H */
