/**
 * @file msgbus.c
 * @brief 消息总线：统一编址 + 帧队列 + 路由表 + 路由器任务 + 端点流量统计
 *
 * 投递方（msgbus_post/post_ex/isr 变体）只负责把消息打包成帧入队；
 * 路由器任务 msgbus_task 独占出队，用专属静态解码缓冲区 s_decode
 * （单消费者，无需互斥）解码 + CRC 校验，再按目的地址分发：
 *   dst 是本板 -> 本地端点处理函数
 *   dst 是外板 -> 查路由表（msgbus_route_add），直接调出口端点处理函数转发
 *
 * 统计：每个端点记录 tx（作为 src 入队成功）/ rx（作为 dst 或出口分发成功）/
 * drop（丢弃：队列满、端点未注册、无路由、cmd 未处理）的帧数和字节数；
 * 解析失败的坏帧无法归属端点，单独全局计数。路由器任务每
 * MSGBUS_STATS_PERIOD_MS 上报一次非零端点。
 */
#include "msgbus.h"
#include "bsp_init.h"
#include "bsp_device.h"   /* BSP_RECORD_xxx */
#include "crc16.h"
#include "osal.h"
#include <string.h>

#define MSGBUS_QUEUE_DEPTH       16      /* 队列深度（帧） */
#define MSGBUS_TASK_STACK        1024
#define MSGBUS_TASK_PRIO         3
#define MSGBUS_STATS_PERIOD_MS   60000   /* 统计上报周期 */
#define MSGBUS_ROUTE_MAX         8       /* 路由表容量（跨板目的数） */

/* 队列里传的是"打包帧"：原始字节流 + 有效长度 */
typedef struct {
  uint16_t len;
  uint8_t  bytes[MSGBUS_FRAME_MAX];
} msgbus_frame_t;

/* 单端点流量统计（字节数按 payload 计） */
typedef struct {
  uint32_t tx_frames,  tx_bytes;    /* 作为 src 入队成功 */
  uint32_t rx_frames,  rx_bytes;    /* 作为 dst / 路由出口分发成功 */
  uint32_t drop_frames, drop_bytes; /* 丢弃：队列满/端点未注册/无路由/cmd 未处理 */
} msgbus_ep_stats_t;

/* 路由表项：去往 board 的消息经 via 端点出口 */
typedef struct {
  uint8_t           used;
  uint8_t           board;
  msgbus_endpoint_t via;
} msgbus_route_t;

static osal_queue_t     s_queue = NULL;
static msgbus_handler_t s_handlers[MSGBUS_EP_MAX];
static msgbus_ep_stats_t s_stats[MSGBUS_EP_MAX];
static msgbus_route_t   s_routes[MSGBUS_ROUTE_MAX];

/* msgbus_task 专属解码缓冲区：只有路由器任务一个消费者，无需互斥 */
static msgbus_msg_t     s_decode;

static uint32_t         s_bad_frames = 0;   /* 解析失败的坏帧（无法归属端点） */
static uint32_t         s_bad_bytes  = 0;

/* 端点名：和枚举同一张表（MSGBUS_EP_TABLE）展开，仅用于统计日志显示 */
static const char *const s_ep_names[MSGBUS_EP_MAX] = {
#define X(id, str) str,
  MSGBUS_EP_TABLE(X)
#undef X
};

int32_t msgbus_register(msgbus_endpoint_t ep, msgbus_handler_t handler)
{
  if (ep >= MSGBUS_EP_MAX || handler == NULL || s_handlers[ep] != NULL)
  {
    return -1;
  }
  s_handlers[ep] = handler;
  return 0;
}

int32_t msgbus_route_add(uint8_t board, msgbus_endpoint_t via)
{
  if (board == MSGBUS_LOCAL_BOARD_ID || via >= MSGBUS_EP_MAX)
  {
    return -1;
  }
  for (int i = 0; i < MSGBUS_ROUTE_MAX; i++)
  {
    if (s_routes[i].used && s_routes[i].board == board)
    {
      return -1;   /* 重复登记 */
    }
  }
  for (int i = 0; i < MSGBUS_ROUTE_MAX; i++)
  {
    if (!s_routes[i].used)
    {
      s_routes[i].used  = 1;
      s_routes[i].board = board;
      s_routes[i].via   = via;
      return 0;
    }
  }
  return -1;   /* 表满 */
}

/* 查路由：返回出口端点，无路由返回 MSGBUS_EP_MAX */
static msgbus_endpoint_t msgbus_route_find(uint8_t board)
{
  for (int i = 0; i < MSGBUS_ROUTE_MAX; i++)
  {
    if (s_routes[i].used && s_routes[i].board == board)
    {
      return s_routes[i].via;
    }
  }
  return MSGBUS_EP_MAX;
}

/* ---- 打包/解码 ---- */

/* 打包：消息 -> 帧（小端，格式见 msgbus.h），返回 0 成功 */
static int32_t msgbus_pack(msgbus_frame_t *f, msgbus_addr_t src, msgbus_addr_t dst,
                           uint8_t cmd, uint8_t ctrl, const void *data, uint16_t len)
{
  uint16_t crc;

  if (len > MSGBUS_MSG_DATA_MAX)
  {
    len = MSGBUS_MSG_DATA_MAX;
  }

  f->bytes[0] = (uint8_t)(dst & 0xFF);
  f->bytes[1] = (uint8_t)(dst >> 8);
  f->bytes[2] = (uint8_t)(src & 0xFF);
  f->bytes[3] = (uint8_t)(src >> 8);
  f->bytes[4] = cmd;
  f->bytes[5] = ctrl;
  f->bytes[6] = (uint8_t)(len & 0xFF);
  f->bytes[7] = (uint8_t)(len >> 8);
  if (len > 0 && data != NULL)
  {
    memcpy(&f->bytes[MSGBUS_HDR_LEN], data, len);
  }
  crc = crc16_ccitt(f->bytes, MSGBUS_HDR_LEN + len);
  f->bytes[MSGBUS_HDR_LEN + len]     = (uint8_t)(crc & 0xFF);
  f->bytes[MSGBUS_HDR_LEN + len + 1] = (uint8_t)(crc >> 8);
  f->len = MSGBUS_HDR_LEN + len + MSGBUS_CRC_LEN;
  return 0;
}

/* 解码：帧 -> 消息（写入调用者给的缓冲区）。返回 0 成功，-1 帧非法/CRC 错 */
static int32_t msgbus_decode(const msgbus_frame_t *f, msgbus_msg_t *m)
{
  uint16_t len, crc_recv, crc_calc;

  if (f->len < MSGBUS_HDR_LEN + MSGBUS_CRC_LEN)
  {
    return -1;
  }
  len = (uint16_t)(f->bytes[6] | (f->bytes[7] << 8));
  if (len > MSGBUS_MSG_DATA_MAX || f->len != MSGBUS_HDR_LEN + len + MSGBUS_CRC_LEN)
  {
    return -1;
  }
  crc_recv = (uint16_t)(f->bytes[f->len - 2] | (f->bytes[f->len - 1] << 8));
  crc_calc = crc16_ccitt(f->bytes, MSGBUS_HDR_LEN + len);
  if (crc_recv != crc_calc)
  {
    return -1;
  }

  m->dst   = (msgbus_addr_t)(f->bytes[0] | (f->bytes[1] << 8));
  m->src   = (msgbus_addr_t)(f->bytes[2] | (f->bytes[3] << 8));
  m->cmd   = f->bytes[4];
  m->ctrl  = f->bytes[5];
  m->len   = len;
  if (len > 0)
  {
    memcpy(m->data, &f->bytes[MSGBUS_HDR_LEN], len);
  }
  m->crc16 = crc_recv;
  return 0;
}

/* ---- 投递 ---- */

int32_t msgbus_post_ex(msgbus_addr_t src, msgbus_addr_t dst, uint8_t cmd, uint8_t ctrl,
                       const void *data, uint16_t len)
{
  msgbus_frame_t f;
  msgbus_endpoint_t src_ep = MSGBUS_ADDR_EP(src);

  if (s_queue == NULL || src_ep >= MSGBUS_EP_MAX ||
      msgbus_pack(&f, src, dst, cmd, ctrl, data, len) != 0)
  {
    return -1;
  }
  if (len > MSGBUS_MSG_DATA_MAX)
  {
    len = MSGBUS_MSG_DATA_MAX;
  }
  if (osal_queue_send(s_queue, &f, 0) != 0)   /* 满则丢弃（不阻塞投递方） */
  {
    s_stats[src_ep].drop_frames++;
    s_stats[src_ep].drop_bytes += len;
    return -1;
  }
  s_stats[src_ep].tx_frames++;
  s_stats[src_ep].tx_bytes += len;
  return 0;
}

int32_t msgbus_post_ex_isr(msgbus_addr_t src, msgbus_addr_t dst, uint8_t cmd, uint8_t ctrl,
                           const void *data, uint16_t len)
{
  msgbus_frame_t f;
  msgbus_endpoint_t src_ep = MSGBUS_ADDR_EP(src);

  if (s_queue == NULL || src_ep >= MSGBUS_EP_MAX ||
      msgbus_pack(&f, src, dst, cmd, ctrl, data, len) != 0)
  {
    return -1;
  }
  if (len > MSGBUS_MSG_DATA_MAX)
  {
    len = MSGBUS_MSG_DATA_MAX;
  }
  if (osal_queue_send_isr(s_queue, &f) != 0)
  {
    s_stats[src_ep].drop_frames++;
    s_stats[src_ep].drop_bytes += len;
    return -1;
  }
  s_stats[src_ep].tx_frames++;
  s_stats[src_ep].tx_bytes += len;
  return 0;
}

int32_t msgbus_post(msgbus_endpoint_t src_ep, msgbus_endpoint_t dst_ep, uint8_t cmd,
                    const void *data, uint16_t len)
{
  return msgbus_post_ex(MSGBUS_LOCAL_ADDR(src_ep), MSGBUS_LOCAL_ADDR(dst_ep),
                        cmd, 0, data, len);
}

int32_t msgbus_post_isr(msgbus_endpoint_t src_ep, msgbus_endpoint_t dst_ep, uint8_t cmd,
                        const void *data, uint16_t len)
{
  return msgbus_post_ex_isr(MSGBUS_LOCAL_ADDR(src_ep), MSGBUS_LOCAL_ADDR(dst_ep),
                            cmd, 0, data, len);
}

/* ---- 分发（路由器任务上下文） ---- */

/* dst 是本板：本地端点分发；dst 是外板：查路由表交给出口端点转发 */
static void msgbus_dispatch(const msgbus_msg_t *m)
{
  uint8_t dst_board = MSGBUS_ADDR_BOARD(m->dst);
  msgbus_endpoint_t dst_ep = MSGBUS_ADDR_EP(m->dst);
  msgbus_endpoint_t via = dst_ep;

  if (dst_board != MSGBUS_LOCAL_BOARD_ID)
  {
    via = msgbus_route_find(dst_board);
    if (via == MSGBUS_EP_MAX || s_handlers[via] == NULL)
    {
      s_stats[dst_ep < MSGBUS_EP_MAX ? dst_ep : 0].drop_frames++;
      s_stats[dst_ep < MSGBUS_EP_MAX ? dst_ep : 0].drop_bytes += m->len;
      BSP_RECORD_WARN("msgbus: no route to board 0x%02X, dropped", dst_board);
      return;
    }
  }
  else if (dst_ep >= MSGBUS_EP_MAX || s_handlers[dst_ep] == NULL)
  {
    s_stats[dst_ep < MSGBUS_EP_MAX ? dst_ep : 0].drop_frames++;
    s_stats[dst_ep < MSGBUS_EP_MAX ? dst_ep : 0].drop_bytes += m->len;
    BSP_RECORD_WARN("msgbus: dst ep %u not registered, dropped", dst_ep);
    return;
  }

  s_stats[via].rx_frames++;
  s_stats[via].rx_bytes += m->len;
  if (s_handlers[via](m) != 0)
  {
    s_stats[via].drop_frames++;
    s_stats[via].drop_bytes += m->len;
    BSP_RECORD_WARN("msgbus: ep %s cmd 0x%02X not handled",
                    s_ep_names[via], m->cmd);
  }
}

/* ---- 统计上报 ---- */

void msgbus_stats_report(void)
{
  for (int i = 0; i < MSGBUS_EP_MAX; i++)
  {
    const msgbus_ep_stats_t *s = &s_stats[i];

    if (s->tx_frames == 0 && s->rx_frames == 0 && s->drop_frames == 0)
    {
      continue;   /* 无流量的端点不报 */
    }
    BSP_RECORD_INFO("msgbus: %-5s tx %luB/%luF rx %luB/%luF drop %luB/%luF",
                    s_ep_names[i],
                    (unsigned long)s->tx_bytes,  (unsigned long)s->tx_frames,
                    (unsigned long)s->rx_bytes,  (unsigned long)s->rx_frames,
                    (unsigned long)s->drop_bytes, (unsigned long)s->drop_frames);
  }
  if (s_bad_frames != 0)
  {
    BSP_RECORD_WARN("msgbus: bad frames %lu (%lu bytes, undecodable)",
                    (unsigned long)s_bad_frames, (unsigned long)s_bad_bytes);
  }
}

/* ---- 路由器任务：独占出队，解码 + 校验后按目的地址转发，周期上报统计 ---- */
static void msgbus_task(void *arg)
{
  msgbus_frame_t frame;
  uint32_t last_report = osal_tick_get();
  (void)arg;

  while (1)
  {
    if (osal_queue_recv(s_queue, &frame, 1000) == 0)
    {
      if (msgbus_decode(&frame, &s_decode) != 0)
      {
        s_bad_frames++;
        s_bad_bytes += frame.len;
      }
      else
      {
        msgbus_dispatch(&s_decode);
      }
    }

    if ((osal_tick_get() - last_report) >= MSGBUS_STATS_PERIOD_MS)
    {
      msgbus_stats_report();
      last_report = osal_tick_get();
    }
  }
}

/* ---- 自动初始化（level 3 SERVICE）：依赖设备层（level 2）已就绪 ---- */
static int msgbus_init(void)
{
  s_queue = osal_queue_create(sizeof(msgbus_frame_t), MSGBUS_QUEUE_DEPTH);
  if (s_queue == NULL)
  {
    return -1;   /* bsp_init 会统计并打印失败 */
  }
  osal_task_create("msgbus", msgbus_task, NULL, MSGBUS_TASK_STACK, MSGBUS_TASK_PRIO);
  return 0;
}
BSP_SERVICE_INIT(msgbus_init);
