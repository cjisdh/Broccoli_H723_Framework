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
#include <stdio.h>

UART_HandleTypeDef huart1;
DMA_HandleTypeDef  hdma_usart1_rx;

#define UART_RX_DMA_SIZE   512
static uint8_t uart_rx_dma_buf[UART_RX_DMA_SIZE] __attribute__((section(".dma_buffer"), aligned(32)));

/* RX 事件回调：DMA 空闲中断收到数据时上抛（由 bsp_uart 注册） */
static uart_rx_cb_t s_rx_cb = NULL;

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

static void h7_uart_write(const uint8_t *buf, uint32_t len)
{
  HAL_UART_Transmit(&huart1, (uint8_t *)buf, len, 1000);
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
  huart1.Instance                    = USART1;
  huart1.Init.BaudRate               = 115200;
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
  return 0;
}
BSP_DEVICE_INIT(h7_uart_init);
