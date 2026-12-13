#ifndef __BSP_IWDG_H
#define __BSP_IWDG_H

#include "bsp_device.h"

/**
 * 看门狗设备槽位语义：
 *   open()  启动看门狗（不可逆，须在应用就绪后由 app_monitor 显式 open）
 *   write() 喂狗（写任意内容即"报平安"）
 */

/* ---- 平台 ops 契约（无类型依赖） ----
 * 看门狗没有"上电配置"阶段：配置与启动是同一动作且不可逆，
 * 启动（本设备的 open）由应用在就绪后显式调用。 */
typedef struct {
  void (*start)(void);   /* 启动看门狗（一旦启动无法关闭） */
  void (*feed)(void);
} bsp_iwdg_ops_t;

/* 平台实例：stm32h7/h7_iwdg.c 提供 */
extern const bsp_iwdg_ops_t h7_iwdg_ops;

#endif /* __BSP_IWDG_H */
