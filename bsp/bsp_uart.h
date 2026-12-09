#ifndef __BSP_UART_H
#define __BSP_UART_H

#include "bsp_device.h"

/**
 * 调试串口设备语义（流设备，pos 忽略）：
 *   init()  硬件初始化（句柄/GPIO/DMA/环形缓冲），开机自动执行，不使能接收
 *   open()  使能接收（DMA + 空闲中断）
 *   close() 停止接收
 *   read()  从接收环形缓冲读取，返回实际字节数，无数据返回 0
 *   write() 阻塞发送，返回发送的字节数
 *   printf 已重定向到此设备（平台层 h7_uart.c 实现）
 */

#endif /* __BSP_UART_H */
