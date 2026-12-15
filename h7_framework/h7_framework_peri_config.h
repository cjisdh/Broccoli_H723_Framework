#ifndef __H7_FRAMEWORK_PERI_CONFIG_H
#define __H7_FRAMEWORK_PERI_CONFIG_H

/**
 * 本产品外设配置：使能开关 + 参数 + 中断优先级配置表
 *
 * 开关为 0 时：对应 bsp 设备不注册（bsp_device_find 找不到，上层调用
 * 返回 -1 静默降级），平台层对应的开机初始化也不执行。
 * 注意：uart 是调试口（printf/xlog/回显都依赖它），不参与开关。
 *
 * 默认值均可被覆盖（编译器 -D 或上层产品头），产品文件只写差异项：
 *   #define PRODUCT_UART_BAUD 921600
 */

/* ---- 外设开关：默认值可覆盖 ---- */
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

/* ---- 参数表：默认值可覆盖 ----
 * 全部运行参数集中在此，各文件里不再出现散落的 #define 数字。
 * 名称                        默认值   用途（使用处） */
#ifndef PRODUCT_UART_BAUD
#define PRODUCT_UART_BAUD         115200  /* 调试串口波特率（h7_uart.c） */
#endif

#ifndef PRODUCT_UART_RX_DMA_SIZE
#define PRODUCT_UART_RX_DMA_SIZE  512     /* UART RX DMA 缓冲（h7_uart.c，位于 .dma_buffer 段） */
#endif

#ifndef PRODUCT_UART_RX_RB_SIZE
#define PRODUCT_UART_RX_RB_SIZE   1024    /* UART RX 环形缓冲（bsp_uart.c） */
#endif

#ifndef PRODUCT_TIM_DEFAULT_HZ
#define PRODUCT_TIM_DEFAULT_HZ    1000    /* TIM 设备 open 默认频率（bsp_tim.c） */
#endif

#ifndef PRODUCT_KEY_DEBOUNCE_MS
#define PRODUCT_KEY_DEBOUNCE_MS   20      /* 按键软件消抖窗口（bsp_key.c） */
#endif

#ifndef PRODUCT_RTC_USE_LSE
#define PRODUCT_RTC_USE_LSE       0       /* RTC 时钟源：0=LSI（片内），1=LSE（外部 32.768kHz 晶振） */
#endif

/* ---- 中断优先级配置表（X 宏） ----
 *
 * 列：名称 | IRQn | 抢占优先级 | 子优先级
 *
 * H723 为 4 位优先级（0~15，数值越小越高）。
 * FreeRTOS 约定（Core/Inc/FreeRTOSConfig.h：MAX_SYSCALL = 5）：
 *   抢占优先级 0~4  高于内核管理范围，不能调用任何 RTOS API；
 *   5~15            内核管理范围内，中断里可调用 FromISR API。
 *
 * 平台层驱动用法（IRQn/优先级/子优先级全部引用表展开出的常量，不写数字）：
 *   HAL_NVIC_SetPriority(PRODUCT_IRQN_UART1, PRODUCT_IRQ_PRIO_UART1, PRODUCT_IRQ_SUB_UART1);
 *   HAL_NVIC_EnableIRQ(PRODUCT_IRQN_UART1);
 *
 * 新增中断 = 表里加一行，驱动引用自动展开出的常量即可。
 */
#define PRODUCT_IRQ_TABLE(X) \
  X(UART1,     USART1_IRQn,       5,  0) \
  X(UART1_DMA, DMA1_Stream0_IRQn, 5,  0) \
  X(TIM7,      TIM7_IRQn,         5,  0) \
  X(HAL_TICK,  TIM6_DAC_IRQn,    15, 0)

/* IRQ 表展开需要 CMSIS 的 IRQn 枚举：仅在平台头（stm32h7xx_hal.h）已包含
 * 的编译单元展开；只用开关/参数的文件（如 bsp 层）不受影响。 */
#ifdef STM32H7xx_HAL_H

/* 由表展开：中断号 / 抢占优先级 / 子优先级常量（enumerator，编译期常量） */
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
