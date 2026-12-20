#include "main.h"
#include "stm32h7xx_it.h"
#include "h7_board.h"
#include "h7_framework_peri_config.h"
#include "FreeRTOS.h"
#include "task.h"

extern void xPortSysTickHandler(void);
extern TIM_HandleTypeDef htim6;

void NMI_Handler(void)       { while (1) {} }
void MemManage_Handler(void)  { while (1) {} }
void BusFault_Handler(void)   { while (1) {} }
void UsageFault_Handler(void) { while (1) {} }
void DebugMon_Handler(void)   {}

void HardFault_Handler(void);   /* 实现由 CmBacktrace（cmb_fault.S）提供 */

void SysTick_Handler(void)
{
  if (xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED)
    xPortSysTickHandler();
}

void TIM6_DAC_IRQHandler(void)   { HAL_TIM_IRQHandler(&htim6); }

void DMA1_Stream0_IRQHandler(void) { HAL_DMA_IRQHandler(&hdma_usart1_rx); }
void USART1_IRQHandler(void)       { HAL_UART_IRQHandler(&huart1); }

#if PRODUCT_PERI_GPS_EN
void DMA1_Stream1_IRQHandler(void) { HAL_DMA_IRQHandler(&hdma_usart3_rx); }
void USART3_IRQHandler(void)       { HAL_UART_IRQHandler(&huart3); }
#endif

void TIM7_IRQHandler(void) { HAL_TIM_IRQHandler(&htim7); }
