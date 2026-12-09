#ifndef __BSP_KEY_H
#define __BSP_KEY_H

#include "bsp_device.h"

/**
 * 按键设备语义：
 *   init()  GPIO 初始化（开机自动执行）
 *   open/close  NULL（按键无需使能，随时可读）
 *   read()  非阻塞扫描（<=10ms 周期调用），返回 1 表示检测到一次按下，
 *           返回 0 表示无事件。pos/buf/size 参数忽略。
 */

#endif /* __BSP_KEY_H */
