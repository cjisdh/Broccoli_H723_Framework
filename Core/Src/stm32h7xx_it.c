#include "main.h"
#include "stm32h7xx_it.h"
#include "h7_board.h"   /* 平台层：中断处理需要直接访问 HAL 句柄 */

/* FreeRTOS：SVC/PendSV 由内核移植层接管（FreeRTOSConfig.h 中宏映射），
 * SysTick 在内核启动后转发给 xPortSysTickHandler */
#include "FreeRTOS.h"
#include "task.h"

extern void xPortSysTickHandler(void);
extern TIM_HandleTypeDef htim6;   /* HAL 时基定时器（timebase_tim.c） */

void NMI_Handler(void)
{
  while (1) {}
}

/* HardFault_Handler 由 CmBacktrace 的 cmb_fault.S 提供（自动打印调用栈）。
 * MemManage/BusFault/UsageFault 默认未在 SHCSR 使能，此类异常会升级为 HardFault。 */

void MemManage_Handler(void)
{
  while (1) {}
}

void BusFault_Handler(void)
{
  while (1) {}
}

void UsageFault_Handler(void)
{
  while (1) {}
}

/* SVC_Handler / PendSV_Handler 由 FreeRTOS 内核提供，此处不实现 */

void DebugMon_Handler(void) {}
void HardFault_Handler(void);   /* 声明保留，实现由 CmBacktrace 提供 */

void SysTick_Handler(void)
{
  /* 调度器启动后，SysTick 归 FreeRTOS 使用 */
  if (xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED)
  {
    xPortSysTickHandler();
  }
}

/* HAL 1ms 时基（TIM6） */
void TIM6_DAC_IRQHandler(void)
{
  HAL_TIM_IRQHandler(&htim6);
}

/* USART1 RX DMA (DMA1 Stream0) */
void DMA1_Stream0_IRQHandler(void)
{
  HAL_DMA_IRQHandler(&hdma_usart1_rx);
}

void USART1_IRQHandler(void)
{
  HAL_UART_IRQHandler(&huart1);
}

/* TIM7 周期中断（bsp tim 设备，回调在 h7_tim.c 里分发） */
void TIM7_IRQHandler(void)
{
  HAL_TIM_IRQHandler(&htim7);
}
