#ifndef __BSP_IWDG_H
#define __BSP_IWDG_H

#include "bsp_device.h"

/**
 * 看门狗设备槽位语义：
 *   init    NULL（看门狗没有"上电配置"阶段）
 *   open()  启动看门狗（不可逆，须在应用就绪后由 app_monitor 显式 open）
 *   write() 喂狗（写任意内容即"报平安"）
 */

#endif /* __BSP_IWDG_H */
