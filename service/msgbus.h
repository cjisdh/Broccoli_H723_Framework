#ifndef __MSGBUS_H
#define __MSGBUS_H

#include <stdint.h>

/**
 * 消息总线（统一编址 + 帧队列 + 路由器任务 + 路由表）
 *
 * 模型：本地设备、对外通信口、本地应用全部是"端点"（msgbus_endpoint_t）；
 * 完整地址 = 板号 + 端点号（msgbus_addr_t，16bit），本板消息走本地分发，
 * 跨板消息由路由器查路由表交给对应链路层（如 msgbus_link_uart）发出去。
 *
 * 投递方把消息打包成"帧"入队；路由器任务（msgbus_task，level 3 SERVICE
 * 自动创建）出队后用专属解码缓冲区解码、校验 CRC，再按目的地址转发：
 *   dst 是本板 -> 调用目的端点注册的处理函数（本地消费）
 *   dst 是外板 -> 查路由表（msgbus_route_add 登记），交给出口端点处理函数
 *
 * 帧格式（小端；线上协议在此基础上加同步头 0xAA 0x55，见 msgbus_link_uart.c）：
 *   [dst_ep][dst_board][src_ep][src_board][cmd][ctrl][len_lo][len_hi]
 *   [payload...][crc16_lo][crc16_hi]
 *   CRC16-CCITT 覆盖帧头 + payload。
 *
 * ctrl 字节：
 *   bit0     NEED_ACK  要求链路层可靠传输（seq + ACK + 超时重传）
 *   bit1     ACK       本帧是 ACK（链路层消费，不进业务）
 *   bit4~7   seq       可靠传输序号（链路层填）
 *
 * 异常处理：
 *   帧过长/CRC 错      -> 丢弃 + 计数上报
 *   dst 端点未注册     -> 丢弃 + 上报
 *   跨板无路由         -> 丢弃 + 上报
 *   处理函数返回非 0   -> 视为该端点不识别此 cmd，上报（回调里 switch-case
 *                         的 default 返回 -1 即可）
 *
 * 用法：
 *   msgbus_register(MSGBUS_EP_COMM, comm_handler);        // 本地消费端点
 *   msgbus_route_add(0x02, MSGBUS_EP_UART);               // 板 0x02 经 UART 链路到达
 *   msgbus_post(MSGBUS_EP_KEY, MSGBUS_EP_COMM, MSGBUS_CMD_DATA, NULL, 0);  // 板内
 *   msgbus_post_reliable(MSGBUS_EP_COMM, MSGBUS_ADDR(0x02, MSGBUS_EP_COMM),
 *                        MSGBUS_CMD_DATA, buf, n);        // 跨板 + 可靠传输
 *   msgbus_post_isr(...);                                 // 中断上下文投递（板内）
 */

/* 本板板号：多板级联时每块板烧不同值；可用 -D 覆盖 */
#ifndef MSGBUS_LOCAL_BOARD_ID
#define MSGBUS_LOCAL_BOARD_ID   0x01
#endif

#define MSGBUS_MSG_DATA_MAX   64    /* 单条消息 payload 上限（字节），超长截断 */
#define MSGBUS_HDR_LEN        8     /* 帧头：dst/src 地址 + cmd + ctrl + len */
#define MSGBUS_CRC_LEN        2     /* 帧尾：crc16 */
#define MSGBUS_FRAME_MAX      (MSGBUS_HDR_LEN + MSGBUS_MSG_DATA_MAX + MSGBUS_CRC_LEN)

/* ---- 编址：地址 = 板号 << 8 | 端点号 ---- */
typedef uint16_t msgbus_addr_t;

#define MSGBUS_ADDR(board, ep)    ((msgbus_addr_t)((((uint16_t)(board)) << 8) | ((uint8_t)(ep))))
#define MSGBUS_ADDR_BOARD(addr)   ((uint8_t)((addr) >> 8))
#define MSGBUS_ADDR_EP(addr)      ((msgbus_endpoint_t)((addr) & 0xFF))
#define MSGBUS_LOCAL_ADDR(ep)     MSGBUS_ADDR(MSGBUS_LOCAL_BOARD_ID, (ep))

/* ---- ctrl 字节 ---- */
#define MSGBUS_CTRL_NEED_ACK      0x01
#define MSGBUS_CTRL_ACK           0x02
#define MSGBUS_CTRL_SEQ_MASK      0xF0
#define MSGBUS_CTRL_SEQ(n)        ((uint8_t)(((n) & 0x0F) << 4))
#define MSGBUS_CTRL_GET_SEQ(c)    (((c) & MSGBUS_CTRL_SEQ_MASK) >> 4)

/* 端点登记表（X-macro）：本地设备 / 对外通信口 / 本地应用全部在此登记。
 * 加端点只改这一张表——枚举常量和日志用的名字字符串都由它展开生成，
 * 两处永远同步。字符串仅用于日志显示，路由分发用的是枚举下标。 */
#define MSGBUS_EP_TABLE(X)                    \
  X(LED,   "LED")   /* ---- 本地设备 ---- */  \
  X(KEY,   "KEY")                             \
  X(FLASH, "FLASH")                           \
  X(TIM,   "TIM")                             \
  X(RTC,   "RTC")                             \
  X(IWDG,  "IWDG")                            \
  X(GPS,   "GPS")                             \
  X(UART,  "UART")  /* ---- 对外通信口 ---- */ \
  X(SPI,   "SPI")                             \
  X(I2C,   "I2C")                             \
  X(CAN,   "CAN")                             \
  X(COMM,  "COMM")  /* ---- 本地应用 ---- */

typedef enum {
#define X(id, str) MSGBUS_EP_##id,
  MSGBUS_EP_TABLE(X)
#undef X
  MSGBUS_EP_MAX
} msgbus_endpoint_t;

/* cmd 分配约定：0x00~0x0F 总线通用；0x10 起各端点自定义（定义在端点自己的头文件里） */
#define MSGBUS_CMD_DATA     0x00    /* 普通数据（透传/回显等默认语义） */
#define MSGBUS_CMD_HB       0x01    /* 心跳（链路层消费，不进业务） */
#define MSGBUS_CMD_USER     0x10    /* 端点自定义 cmd 起点 */

/* 解码后的消息：帧字段 + payload + 帧携带的 CRC */
typedef struct {
  msgbus_addr_t dst;                   /* 接收方地址（板号 + 端点号） */
  msgbus_addr_t src;                   /* 发送方地址（板号 + 端点号） */
  uint8_t  cmd;                        /* 消息命令号，接收方回调里 switch-case 分发 */
  uint8_t  ctrl;                       /* NEED_ACK / ACK / seq，见 MSGBUS_CTRL_xxx */
  uint16_t len;                        /* data 有效长度 */
  uint8_t  data[MSGBUS_MSG_DATA_MAX];
  uint16_t crc16;                      /* 帧携带的 CRC16（解码时已校验通过） */
} msgbus_msg_t;

/* 端点处理函数：在总线路由器任务上下文调用。
 * 返回 0 = 已处理；非 0 = 不识别此 cmd/参数，总线统一上报 */
typedef int32_t (*msgbus_handler_t)(const msgbus_msg_t *msg);

/** 注册端点处理函数；重复注册或参数非法返回 -1 */
int32_t msgbus_register(msgbus_endpoint_t ep, msgbus_handler_t handler);

/** 登记路由：去往 board 的消息经 via 端点（链路层）出口；重复登记返回 -1 */
int32_t msgbus_route_add(uint8_t board, msgbus_endpoint_t via);

/** 打包并投递（完整地址 + ctrl）。payload 超长截断；队列满/参数错返回 -1 */
int32_t msgbus_post_ex(msgbus_addr_t src, msgbus_addr_t dst, uint8_t cmd, uint8_t ctrl,
                       const void *data, uint16_t len);
int32_t msgbus_post_ex_isr(msgbus_addr_t src, msgbus_addr_t dst, uint8_t cmd, uint8_t ctrl,
                           const void *data, uint16_t len);

/** 板内投递（最常用）：源和目的都是本板端点 */
int32_t msgbus_post(msgbus_endpoint_t src_ep, msgbus_endpoint_t dst_ep, uint8_t cmd,
                    const void *data, uint16_t len);

/** 板内投递（中断上下文，不等待） */
int32_t msgbus_post_isr(msgbus_endpoint_t src_ep, msgbus_endpoint_t dst_ep, uint8_t cmd,
                        const void *data, uint16_t len);

/** 跨板可靠投递：要求出口链路层 seq + ACK + 超时重传 */
#define msgbus_post_reliable(src_ep, dst_addr, cmd, data, len) \
  msgbus_post_ex(MSGBUS_LOCAL_ADDR(src_ep), (dst_addr), (cmd), \
                 MSGBUS_CTRL_NEED_ACK, (data), (len))

/** 立即打印一次总线统计（也用于串口 's' 命令）；路由器任务每 60s 自动调一次 */
void msgbus_stats_report(void);

#endif /* __MSGBUS_H */
