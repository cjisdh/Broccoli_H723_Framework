/**
 * @file h7_uart.c
 * @brief 调试串口 USART1 (PA9/PA10), 115200-8-N-1
 *
 * 本文件只放协议层：硬件配置、DMA/中断、原始收发。
 * RX 链路：DMA + 空闲中断 (ReceiveToIdle) -> 注册的回调（原始数据上抛，
 *   环形缓冲等"功能代码"在 bsp_uart.c）
 *   - DMA 目标缓冲必须在 AXI SRAM 的 Non-Cacheable 区（.dma_buffer 段，
 *     见 h723_flash.sct / MPU_Config），否则 D-Cache 会导致读到旧数据
 * TX：阻塞式 HAL_UART_Transmit（日志量小，简单可靠）
 *
 * init 只配置硬件（句柄/DMA），接收的使能/失能独立为
 * rx_start/rx_stop，由 bsp 设备层映射为 open/close。
 */
#include "h7_board.h"
#include "bsp_init.h"
#include "h7_framework_peri_config.h"                /* PRODUCT_UART_BAUD */
#include "h7_framework_gpio_config.h"    /* UART1_TX/RX 引脚 */
#include "osal.h"
#include <stdio.h>

UART_HandleTypeDef huart1;
DMA_HandleTypeDef  hdma_usart1_rx;

#define UART_RX_DMA_SIZE   512
static uint8_t uart_rx_dma_buf[UART_RX_DMA_SIZE] __attribute__((section(".dma_buffer"), aligned(32)));

/* RX 事件回调：DMA 空闲中断收到数据时上抛（由 bsp_uart 注册） */
static uart_rx_cb_t s_rx_cb = NULL;

/* TX 互斥：日志（xlog）、回显（app_comm）、printf（fputc）共用一条
 * 阻塞式 HAL TX，任务并发打印时必须互斥，否则输出交错/截断。
 * 中断/异常上下文（如 CmBacktrace 在 HardFault 里打印）跳过加锁，尽力发送。 */
static osal_mutex_t s_tx_mutex = NULL;

static void h7_uart_set_rx_callback(uart_rx_cb_t cb)
{
  s_rx_cb = cb;
}

static void uart_rx_start(void)
{
  HAL_UARTEx_ReceiveToIdle_DMA(&huart1, uart_rx_dma_buf, UART_RX_DMA_SIZE);
  /* 只保留空闲中断和传输完成中断，关掉半传输中断减少打扰 */
  __HAL_DMA_DISABLE_IT(&hdma_usart1_rx, DMA_IT_HT);
}

/* 使能/失能接收：对应设备框架的 open/close */
static void h7_uart_rx_start(void)
{
  uart_rx_start();
}

static void h7_uart_rx_stop(void)
{
  HAL_UART_DMAStop(&huart1);
}

/* DMA 空闲中断回调：原始数据上抛给注册的回调后立刻重启接收（无锁设计） */
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
  if (huart->Instance == USART1)
  {
    if (s_rx_cb != NULL)
    {
      s_rx_cb(uart_rx_dma_buf, Size);
    }
    uart_rx_start();
  }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1)
  {
    uart_rx_start();   /* 出错（如溢出）后恢复接收 */
  }
}

/* 所有 TX 的唯一出口（bsp uart_write 和 fputc 都汇聚到这里），在此加锁 */
static void h7_uart_write(const uint8_t *buf, uint32_t len)
{
  int32_t in_isr = osal_in_isr();

  if (!in_isr && s_tx_mutex != NULL)
  {
    osal_mutex_lock(s_tx_mutex, OSAL_WAIT_FOREVER);
  }
  HAL_UART_Transmit(&huart1, (uint8_t *)buf, len, 1000);
  if (!in_isr && s_tx_mutex != NULL)
  {
    osal_mutex_unlock(s_tx_mutex);
  }
}

const bsp_uart_ops_t h7_uart_ops = {
  .rx_start        = h7_uart_rx_start,
  .rx_stop         = h7_uart_rx_stop,
  .write           = h7_uart_write,
  .set_rx_callback = h7_uart_set_rx_callback,
};

/* 告诉链接器不使用半主机模式（标准 C 库 + fputc 重定向时需要） */
__asm(".global __use_no_semihosting\n\t");

/* printf 重定向 */
int fputc(int ch, FILE *f)
{
  (void)f;
  h7_uart_write((const uint8_t *)&ch, 1);
  return ch;
}

/* ---- 开机自动初始化（level 2 DEVICE） ----
 * 平台层只管硬件：句柄/DMA 配置进 initcall 表，然后返回。
 * 环形缓冲等功能代码在 bsp_uart.c，使能接收（open）由应用决定。 */
static int h7_uart_init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* ---- 底层资源：时钟 / 复用引脚 / DMA / NVIC ---- */
  __HAL_RCC_USART1_CLK_ENABLE();
  h7_gpio_clk_enable(UART1_TX_PORT);
  h7_gpio_clk_enable(UART1_RX_PORT);
  __HAL_RCC_DMA1_CLK_ENABLE();

  GPIO_InitStruct.Mode      = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull      = GPIO_PULLUP;
  GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.Alternate = UART1_AF;

  GPIO_InitStruct.Pin = UART1_TX_PIN;
  HAL_GPIO_Init(UART1_TX_PORT, &GPIO_InitStruct);
  GPIO_InitStruct.Pin = UART1_RX_PIN;
  HAL_GPIO_Init(UART1_RX_PORT, &GPIO_InitStruct);

  /* RX DMA（DMA1 访问不了 DTCM，缓冲必须在 AXI SRAM 的 .dma_buffer 段） */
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
  if (HAL_DMA_Init(&hdma_usart1_rx) != HAL_OK)
  {
    Error_Handler();
  }
  __HAL_LINKDMA((&huart1), hdmarx, hdma_usart1_rx);

  HAL_NVIC_SetPriority(DMA1_Stream0_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(DMA1_Stream0_IRQn);
  HAL_NVIC_SetPriority(USART1_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(USART1_IRQn);

  /* ---- 协议参数 ---- */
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
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }

  s_tx_mutex = osal_mutex_create();   /* TX 互斥锁，见 h7_uart_write */
  return 0;
}
BSP_DEVICE_INIT(h7_uart_init);
