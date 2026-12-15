#ifndef __APP_MONITOR_H
#define __APP_MONITOR_H

#include <stdint.h>

/**
 * 任务心跳注册：每个业务任务把自己的心跳计数器注册给 monitor 任务。
 * monitor 每 500ms 检查所有已注册心跳都在翻转才喂狗。
 * 任务创建前（BSP_APP_INIT 阶段）调用即可，启动顺序无关。
 * @return 0 成功；-1 失败（槽位已满，该任务将不被监控）
 */
int32_t app_monitor_register(volatile uint32_t *heartbeat);

#endif /* __APP_MONITOR_H */
