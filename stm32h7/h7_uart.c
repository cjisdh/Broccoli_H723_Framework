/**
 * @file h7_uart.c
 * @brief UART 平台层：USART1 调试口，USART3 GPS
 *
 * 只放协议层（句柄/DMA/NVIC/原始收发/回调分发），环形缓冲在 bsp 层。
 * DMA 缓冲须位于 .dma_buffer 段（Non-Cacheable AXI SRAM）。
 * TX 为阻塞发送，任务上下文经 osal_mutex 互斥，ISR 上下文跳过锁。
 */
#include "h7_board.h"
#include "bsp_init.h"
#include "h7_framework_peri_config.h"
#include "h7_framework_gpio_config.h"
#include "bsp_uart.h"
#include "osal.h"
#include <stdio.h>

/* ---- USART1：调试口（printf/xlog/回显），不受 PRODUCT_PERI 开关控制 ---- */

UART_HandleTypeDef huart1;
DMA_HandleTypeDef  hdma_usart1_rx;

static uint8_t s_uart1_rx_dma_buf[PRODUCT_UART_RX_DMA_SIZE]
    __attribute__((section(".dma_buffer"), aligned(32)));

static uart_rx_cb_t s_uart1_rx_cb = NULL;
static osal_mutex_t s_uart1_tx_mutex = NULL;

static void uart1_rx_start(void)
{
  HAL_UARTEx_ReceiveToIdle_DMA(&huart1, s_uart1_rx_dma_buf, PRODUCT_UART_RX_DMA_SIZE);
  __HAL_DMA_DISABLE_IT(&hdma_usart1_rx, DMA_IT_HT);
}

static void h7_uart1_rx_start(void) { uart1_rx_start(); }
static void h7_uart1_rx_stop(void)  { HAL_UART_DMAStop(&huart1); }
static void h7_uart1_set_rx_cb(uart_rx_cb_t cb) { s_uart1_rx_cb = cb; }

static void h7_uart1_write(const uint8_t *buf, uint32_t len)
{
  int32_t in_isr = osal_in_isr();
  if (!in_isr && s_uart1_tx_mutex != NULL)
    osal_mutex_lock(s_uart1_tx_mutex, OSAL_WAIT_FOREVER);
  HAL_UART_Transmit(&huart1, (uint8_t *)buf, len, 1000);
  if (!in_isr && s_uart1_tx_mutex != NULL)
    osal_mutex_unlock(s_uart1_tx_mutex);
}

const bsp_uart_ops_t h7_uart1_ops = {
  .rx_start        = h7_uart1_rx_start,
  .rx_stop         = h7_uart1_rx_stop,
  .write           = h7_uart1_write,
  .set_rx_callback = h7_uart1_set_rx_cb,
};

__asm(".global __use_no_semihosting\n\t");
int fputc(int ch, FILE *f)
{
  (void)f;
  h7_uart1_write((const uint8_t *)&ch, 1);
  return ch;
}

static int h7_uart1_init(void)
{
  __HAL_RCC_USART1_CLK_ENABLE();
  __HAL_RCC_DMA1_CLK_ENABLE();
  h7_gpio_init_table(BOARD_UART1_PINS, BOARD_UART1_PIN_COUNT);

  hdma_usart1_rx.Instance                 = DMA1_Stream0;
  hdma_usart1_rx.Init.Request             = DMA_REQUEST_USART1_RX;
  hdma_usart1_rx.Init.Direction           = DMA_PERIPH_TO_MEMORY;
  hdma_usart1_rx.Init.PeriphInc           = DMA_PINC_DISABLE;
  hdma_usart1_rx.Init.MemInc              = DMA_MINC_ENABLE;
  hdma_usart1_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
  hdma_usart1_rx.Init.MemDataAlignment    = DMA_MDATAALIGN_BYTE;
  hdma_usart1_rx.Init.Mode                = DMA_NORMAL;
  hdma_usart1_rx.Init.Priority            = DMA_PRIORITY_HIGH;
  hdma_usart1_rx.Init.FIFOMode            = DMA_FIFOMODE_DISABLE;
  if (HAL_DMA_Init(&hdma_usart1_rx) != HAL_OK) Error_Handler();
  __HAL_LINKDMA((&huart1), hdmarx, hdma_usart1_rx);

  HAL_NVIC_SetPriority(PRODUCT_IRQN_UART1_DMA, PRODUCT_IRQ_PRIO_UART1_DMA, PRODUCT_IRQ_SUB_UART1_DMA);
  HAL_NVIC_EnableIRQ(PRODUCT_IRQN_UART1_DMA);
  HAL_NVIC_SetPriority(PRODUCT_IRQN_UART1, PRODUCT_IRQ_PRIO_UART1, PRODUCT_IRQ_SUB_UART1);
  HAL_NVIC_EnableIRQ(PRODUCT_IRQN_UART1);

  huart1.Instance                    = USART1;
  huart1.Init.BaudRate               = PRODUCT_UART_BAUD;
  huart1.Init.WordLength             = UART_WORDLENGTH_8B;
  huart1.Init.StopBits               = UART_STOPBITS_1;
  huart1.Init.Parity                 = UART_PARITY_NONE;
  huart1.Init.Mode                   = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl              = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling           = UART_OVERSAMPLING_16;
  huart1.Init.OneBitSampling         = UART_ONE_BIT_SAMPLE_DISABLE;
  huart1.Init.ClockPrescaler         = UART_PRESCALER_DIV1;
  huart1.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart1) != HAL_OK) Error_Handler();

  s_uart1_tx_mutex = osal_mutex_create();
  return 0;
}
BSP_DEVICE_INIT(h7_uart1_init);

#if PRODUCT_PERI_GPS_EN
/* ---- USART3：GPS（ATGM336H-5N，NMEA 输入） ---- */

UART_HandleTypeDef huart3;
DMA_HandleTypeDef  hdma_usart3_rx;

static uint8_t s_uart3_rx_dma_buf[PRODUCT_GPS_UART_RX_DMA_SIZE]
    __attribute__((section(".dma_buffer"), aligned(32)));

static uart_rx_cb_t s_uart3_rx_cb = NULL;
static osal_mutex_t s_uart3_tx_mutex = NULL;

static void uart3_rx_start(void)
{
  HAL_UARTEx_ReceiveToIdle_DMA(&huart3, s_uart3_rx_dma_buf, PRODUCT_GPS_UART_RX_DMA_SIZE);
  __HAL_DMA_DISABLE_IT(&hdma_usart3_rx, DMA_IT_HT);
}

static void h7_uart3_rx_start(void) { uart3_rx_start(); }
static void h7_uart3_rx_stop(void)  { HAL_UART_DMAStop(&huart3); }
static void h7_uart3_set_rx_cb(uart_rx_cb_t cb) { s_uart3_rx_cb = cb; }

static void h7_uart3_write(const uint8_t *buf, uint32_t len)
{
  int32_t in_isr = osal_in_isr();
  if (!in_isr && s_uart3_tx_mutex != NULL)
    osal_mutex_lock(s_uart3_tx_mutex, OSAL_WAIT_FOREVER);
  HAL_UART_Transmit(&huart3, (uint8_t *)buf, len, 1000);
  if (!in_isr && s_uart3_tx_mutex != NULL)
    osal_mutex_unlock(s_uart3_tx_mutex);
}

const bsp_uart_ops_t h7_uart3_ops = {
  .rx_start        = h7_uart3_rx_start,
  .rx_stop         = h7_uart3_rx_stop,
  .write           = h7_uart3_write,
  .set_rx_callback = h7_uart3_set_rx_cb,
};

static int h7_uart3_init(void)
{
  __HAL_RCC_USART3_CLK_ENABLE();
  __HAL_RCC_DMA1_CLK_ENABLE();
  h7_gpio_init_table(BOARD_UART3_PINS, BOARD_UART3_PIN_COUNT);

  hdma_usart3_rx.Instance                 = DMA1_Stream1;
  hdma_usart3_rx.Init.Request             = DMA_REQUEST_USART3_RX;
  hdma_usart3_rx.Init.Direction           = DMA_PERIPH_TO_MEMORY;
  hdma_usart3_rx.Init.PeriphInc           = DMA_PINC_DISABLE;
  hdma_usart3_rx.Init.MemInc              = DMA_MINC_ENABLE;
  hdma_usart3_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
  hdma_usart3_rx.Init.MemDataAlignment    = DMA_MDATAALIGN_BYTE;
  hdma_usart3_rx.Init.Mode                = DMA_NORMAL;
  hdma_usart3_rx.Init.Priority            = DMA_PRIORITY_HIGH;
  hdma_usart3_rx.Init.FIFOMode            = DMA_FIFOMODE_DISABLE;
  if (HAL_DMA_Init(&hdma_usart3_rx) != HAL_OK) Error_Handler();
  __HAL_LINKDMA((&huart3), hdmarx, hdma_usart3_rx);

  HAL_NVIC_SetPriority(PRODUCT_IRQN_UART3_DMA, PRODUCT_IRQ_PRIO_UART3_DMA, PRODUCT_IRQ_SUB_UART3_DMA);
  HAL_NVIC_EnableIRQ(PRODUCT_IRQN_UART3_DMA);
  HAL_NVIC_SetPriority(PRODUCT_IRQN_UART3, PRODUCT_IRQ_PRIO_UART3, PRODUCT_IRQ_SUB_UART3);
  HAL_NVIC_EnableIRQ(PRODUCT_IRQN_UART3);

  huart3.Instance                    = USART3;
  huart3.Init.BaudRate               = PRODUCT_GPS_UART_BAUD;
  huart3.Init.WordLength             = UART_WORDLENGTH_8B;
  huart3.Init.StopBits               = UART_STOPBITS_1;
  huart3.Init.Parity                 = UART_PARITY_NONE;
  huart3.Init.Mode                   = UART_MODE_TX_RX;
  huart3.Init.HwFlowCtl              = UART_HWCONTROL_NONE;
  huart3.Init.OverSampling           = UART_OVERSAMPLING_16;
  huart3.Init.OneBitSampling         = UART_ONE_BIT_SAMPLE_DISABLE;
  huart3.Init.ClockPrescaler         = UART_PRESCALER_DIV1;
  huart3.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart3) != HAL_OK) Error_Handler();

  s_uart3_tx_mutex = osal_mutex_create();
  return 0;
}
BSP_DEVICE_INIT(h7_uart3_init);

#endif /* PRODUCT_PERI_GPS_EN */

/* ---- HAL 回调：覆盖 weak 实现，全工程唯一，按实例分发 ---- */

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
  if (huart->Instance == USART1)
  {
    if (s_uart1_rx_cb != NULL) s_uart1_rx_cb(s_uart1_rx_dma_buf, Size);
    uart1_rx_start();
  }
#if PRODUCT_PERI_GPS_EN
  else if (huart->Instance == USART3)
  {
    if (s_uart3_rx_cb != NULL) s_uart3_rx_cb(s_uart3_rx_dma_buf, Size);
    uart3_rx_start();
  }
#endif
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
  if      (huart->Instance == USART1) uart1_rx_start();
#if PRODUCT_PERI_GPS_EN
  else if (huart->Instance == USART3) uart3_rx_start();
#endif
}
