#ifndef __MSGBUS_LINK_UART_H
#define __MSGBUS_LINK_UART_H

#include <stdint.h>

/**
 * msgbus UART 链路层：把总线帧送上串口线，或从串口线收回来
 *
 * 线上帧格式（在总线帧基础上加 2 字节同步头）：
 *   [0xAA][0x55][dst_ep][dst_board][src_ep][src_board][cmd][ctrl]
 *   [len_lo][len_hi][payload...][crc16_lo][crc16_hi]
 *
 * 职责：
 *   - 接收：字节流状态机（同步头 -> 帧头 -> payload+CRC），支持半包/粘包重组；
 *     合法帧注入总线；不属于帧的裸字节（人敲的调试命令）转给控制台回调
 *   - 发送：注册为 MSGBUS_EP_UART 端点处理函数，路由器转来的消息加同步头
 *     和 CRC 后从串口发出
 *   - 可靠传输：ctrl 带 NEED_ACK 的消息分配 seq 并留存副本，收到对端 ACK
 *     才罢休，否则超时重传（MSGBUS_LINK_RETRY_xxx）
 *   - 心跳：周期性向对端板发 MSGBUS_CMD_HB 帧；超过
 *     MSGBUS_LINK_HB_TIMEOUT_MS 没收到对端任何帧则判定链路 down
 *
 * 以下参数均可 -D 覆盖：
 */

#ifndef MSGBUS_LINK_PEER_BOARD
#define MSGBUS_LINK_PEER_BOARD       0x02   /* 对端板板号 */
#endif
#define MSGBUS_LINK_HB_PERIOD_MS     60000    /* 心跳发送周期 */
#define MSGBUS_LINK_HB_TIMEOUT_MS    180000   /* 超过这么久没收到对端帧 = 链路 down（3 个心跳周期） */
#define MSGBUS_LINK_RETRY_SLOTS      4      /* 可靠传输在途消息槽位数 */
#define MSGBUS_LINK_RETRY_TIMEOUT_MS 300    /* ACK 超时（多久没收到 ACK 就重传） */
#define MSGBUS_LINK_RETRY_MAX        3      /* 最大重传次数，用尽则丢弃并计 tx_fail */

/* 控制台回调：串口收到的不属于任何帧的裸字节（人敲的调试命令）交给它 */
typedef void (*msgbus_console_cb_t)(uint8_t byte);
void msgbus_link_uart_set_console_cb(msgbus_console_cb_t cb);

/** 打印一次链路层统计（串口 's' 命令会调；链路任务每 60s 也自动报） */
void msgbus_link_uart_stats(void);

/** 链路状态：1 = 对端在线（心跳/数据正常），0 = 掉线 */
int msgbus_link_uart_is_up(void);

#endif /* __MSGBUS_LINK_UART_H */
