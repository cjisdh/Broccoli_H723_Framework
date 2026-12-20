/**
 * @file msgbus_link_uart.c
 * @brief msgbus UART 链路层：线上帧收发 + 半包重组 + ACK 重传 + 心跳
 *
 * 数据通路：
 *   发出：路由器 -> EP_UART 处理函数 link_tx -> 组线上帧 -> 串口
 *         （NEED_ACK 的消息留存副本进重传表，收到 ACK 才清除）
 *   收到：串口字节流 -> 状态机组帧（半包存着等下次，粘包逐帧切）
 *         -> ACK 帧       ：匹配重传表，清除副本（不进总线）
 *         -> NEED_ACK 帧  ：先回 ACK，再注入总线
 *         -> 心跳帧       ：刷新对端在线时间（不进总线）
 *         -> 普通帧       ：注入总线（路由器按地址分发）
 *         -> 裸字节       ：控制台回调（人敲的调试命令）
 *
 * 链路任务 5ms 一轮：读串口、扫重传表、发心跳、判链路 up/down、周期统计。
 */
#include "msgbus_link_uart.h"
#include "msgbus.h"
#include "bsp_device.h"
#include "bsp_init.h"
#include "h7_framework_peri_config.h"
#include "crc16.h"
#include "osal.h"
#include <string.h>

#define LINK_SYNC0        0xAA
#define LINK_SYNC1        0x55
#define LINK_SYNC_LEN     2
#define LINK_WIRE_MAX     (LINK_SYNC_LEN + MSGBUS_FRAME_MAX)

#define LINK_TASK_STACK   512
#define LINK_TASK_PRIO    3
#define LINK_POLL_MS      5
#define LINK_STATS_PERIOD_MS  60000

/* ---- 接收状态机 ---- */
typedef enum {
  RX_SYNC0 = 0,   /* 等 0xAA */
  RX_SYNC1,       /* 等 0x55 */
  RX_HDR,         /* 收帧头 */
  RX_BODY,        /* 收 payload + CRC */
} rx_state_t;

/* ---- 可靠传输重传槽位 ---- */
typedef struct {
  uint8_t       used;
  uint8_t       seq;
  uint8_t       retries;    /* 已重传次数 */
  uint32_t      last_ms;    /* 最近一次发送时间 */
  msgbus_addr_t dst;
  msgbus_addr_t src;
  uint8_t       cmd;
  uint8_t       ctrl;       /* 已填入 seq */
  uint16_t      len;
  uint8_t       data[MSGBUS_MSG_DATA_MAX];
} retry_slot_t;

/* ---- 链路统计 ---- */
typedef struct {
  uint32_t tx_frames, tx_bytes;   /* 发到线上的业务帧 */
  uint32_t rx_frames, rx_bytes;   /* 从线上收到并注入总线的业务帧 */
  uint32_t rx_bad;                /* CRC 错/长度非法的坏帧 */
  uint32_t ack_rx;                /* 收到的 ACK 数 */
  uint32_t tx_fail;               /* 重传用尽仍失败的帧数 */
  uint32_t hb_tx, hb_rx;          /* 心跳收/发数 */
} link_stats_t;

static rx_state_t   s_state = RX_SYNC0;
static uint8_t      s_hdr[MSGBUS_HDR_LEN];
static uint16_t     s_hdr_cnt;
static uint8_t      s_body[MSGBUS_MSG_DATA_MAX + MSGBUS_CRC_LEN];
static uint16_t     s_body_cnt;
static uint16_t     s_body_len;   /* 期望的 payload + CRC 总长 */

static retry_slot_t s_slots[MSGBUS_LINK_RETRY_SLOTS];
static uint8_t      s_seq;        /* 发送方序号（4bit 轮转） */
static link_stats_t s_stats;

static uint32_t     s_last_rx_ms; /* 最近一次收到对端任何合法帧的时间 */
static int          s_timer_started = 0;  /* 0 = 尚未用任务时基初始化（见 link_state_poll） */
static int          s_link_up = 1;

static msgbus_console_cb_t s_console_cb;

void msgbus_link_uart_set_console_cb(msgbus_console_cb_t cb)
{
  s_console_cb = cb;
}

int msgbus_link_uart_is_up(void)
{
  return s_link_up;
}

/* ---- 线上发送 ---- */

/* 组线上帧（同步头 + 总线帧 + CRC）并发出；返回发出的字节数 */
static uint32_t link_wire_send(msgbus_addr_t dst, msgbus_addr_t src,
                               uint8_t cmd, uint8_t ctrl,
                               const uint8_t *data, uint16_t len)
{
  uint8_t  buf[LINK_WIRE_MAX];
  uint16_t crc, n = 0;

  if (len > MSGBUS_MSG_DATA_MAX)
  {
    len = MSGBUS_MSG_DATA_MAX;
  }

  buf[n++] = LINK_SYNC0;
  buf[n++] = LINK_SYNC1;
  buf[n++] = (uint8_t)(dst & 0xFF);
  buf[n++] = (uint8_t)(dst >> 8);
  buf[n++] = (uint8_t)(src & 0xFF);
  buf[n++] = (uint8_t)(src >> 8);
  buf[n++] = cmd;
  buf[n++] = ctrl;
  buf[n++] = (uint8_t)(len & 0xFF);
  buf[n++] = (uint8_t)(len >> 8);
  if (len > 0 && data != NULL)
  {
    memcpy(&buf[n], data, len);
    n = (uint16_t)(n + len);
  }
  crc = crc16_ccitt(&buf[LINK_SYNC_LEN], MSGBUS_HDR_LEN + len);
  buf[n++] = (uint8_t)(crc & 0xFF);
  buf[n++] = (uint8_t)(crc >> 8);

  bsp_device_write("uart1", 0, buf, n);
  return n;
}

/* ---- 可靠传输：重传表 ---- */

static retry_slot_t *slot_alloc(void)
{
  for (int i = 0; i < MSGBUS_LINK_RETRY_SLOTS; i++)
  {
    if (!s_slots[i].used)
    {
      return &s_slots[i];
    }
  }
  return NULL;
}

static uint8_t seq_next(void)
{
  /* 跳过仍在重传表里的 seq，防止 ACK 撞号 */
  for (;;)
  {
    int clash = 0;

    s_seq = (uint8_t)((s_seq + 1) & 0x0F);
    for (int i = 0; i < MSGBUS_LINK_RETRY_SLOTS; i++)
    {
      if (s_slots[i].used && s_slots[i].seq == s_seq)
      {
        clash = 1;
        break;
      }
    }
    if (!clash)
    {
      return s_seq;
    }
  }
}

static void slot_release_by_seq(uint8_t seq)
{
  for (int i = 0; i < MSGBUS_LINK_RETRY_SLOTS; i++)
  {
    if (s_slots[i].used && s_slots[i].seq == seq)
    {
      s_slots[i].used = 0;
      s_stats.ack_rx++;
      return;
    }
  }
}

/* 超时扫描：重传或判失败（链路任务周期调用） */
static void retry_poll(uint32_t now)
{
  for (int i = 0; i < MSGBUS_LINK_RETRY_SLOTS; i++)
  {
    retry_slot_t *s = &s_slots[i];

    if (!s->used || (now - s->last_ms) < MSGBUS_LINK_RETRY_TIMEOUT_MS)
    {
      continue;
    }
    if (s->retries >= MSGBUS_LINK_RETRY_MAX)
    {
      s->used = 0;
      s_stats.tx_fail++;
      BSP_RECORD_WARN("link: ack timeout, msg to board 0x%02X ep %u dropped",
                      MSGBUS_ADDR_BOARD(s->dst), (unsigned)MSGBUS_ADDR_EP(s->dst));
      continue;
    }
    link_wire_send(s->dst, s->src, s->cmd, s->ctrl, s->data, s->len);
    s->retries++;
    s->last_ms = now;
  }
}

/* ---- 端点处理函数：路由器转来的消息从串口发出 ---- */
static int32_t link_tx(const msgbus_msg_t *msg)
{
  uint8_t ctrl = msg->ctrl;

  if (ctrl & MSGBUS_CTRL_NEED_ACK)
  {
    retry_slot_t *s = slot_alloc();

    if (s == NULL)
    {
      return -1;   /* 在途消息满，总线记 drop */
    }
    ctrl |= MSGBUS_CTRL_SEQ(seq_next());
    s->used    = 1;
    s->seq     = MSGBUS_CTRL_GET_SEQ(ctrl);
    s->retries = 0;
    s->last_ms = osal_tick_get();
    s->dst     = msg->dst;
    s->src     = msg->src;
    s->cmd     = msg->cmd;
    s->ctrl    = ctrl;
    s->len     = msg->len;
    if (msg->len > 0)
    {
      memcpy(s->data, msg->data, msg->len);
    }
  }

  link_wire_send(msg->dst, msg->src, msg->cmd, ctrl, msg->data, msg->len);
  s_stats.tx_frames++;
  s_stats.tx_bytes += msg->len;
  return 0;
}

/* ---- 接收 ---- */

/* 收到一帧合法业务帧后的处理 */
static void frame_handle(const uint8_t *hdr, const uint8_t *payload, uint16_t len)
{
  msgbus_addr_t dst = (msgbus_addr_t)(hdr[0] | (hdr[1] << 8));
  msgbus_addr_t src = (msgbus_addr_t)(hdr[2] | (hdr[3] << 8));
  uint8_t cmd  = hdr[4];
  uint8_t ctrl = hdr[5];

  s_last_rx_ms = osal_tick_get();   /* 任何合法帧都算对端在线 */

  /* ACK 帧：清重传表，不进总线 */
  if (ctrl & MSGBUS_CTRL_ACK)
  {
    slot_release_by_seq(MSGBUS_CTRL_GET_SEQ(ctrl));
    return;
  }

  /* 对方要求可靠传输：先回 ACK（地址对调，seq 原样带回） */
  if (ctrl & MSGBUS_CTRL_NEED_ACK)
  {
    link_wire_send(src, dst, cmd,
                   (uint8_t)(MSGBUS_CTRL_ACK | (ctrl & MSGBUS_CTRL_SEQ_MASK)),
                   NULL, 0);
  }

  /* 心跳：只统计，不进总线 */
  if (cmd == MSGBUS_CMD_HB)
  {
    s_stats.hb_rx++;
    return;
  }

  /* 业务帧：注入总线（路由器按地址分发，可能就是要再转发出去的跨板帧） */
  if (msgbus_post_ex(src, dst, cmd, ctrl, payload, len) == 0)
  {
    s_stats.rx_frames++;
    s_stats.rx_bytes += len;
  }
}

/* 字节流状态机：半包存状态等下次，粘包逐帧切，裸字节给控制台 */
static void rx_feed(uint8_t b)
{
  switch (s_state)
  {
  case RX_SYNC0:
    if (b == LINK_SYNC0)
    {
      s_state = RX_SYNC1;
    }
    else if (s_console_cb != NULL)
    {
      s_console_cb(b);   /* 不是帧：当人敲的命令处理 */
    }
    break;

  case RX_SYNC1:
    if (b == LINK_SYNC1)
    {
      s_hdr_cnt = 0;
      s_state = RX_HDR;
    }
    else if (b == LINK_SYNC0)
    {
      /* 连续 0xAA：上一字节不是同步头的一部分，补交控制台后继续等 0x55 */
      if (s_console_cb != NULL)
      {
        s_console_cb(LINK_SYNC0);
      }
    }
    else
    {
      /* 0xAA 后面不是 0x55：两个字节都不属于帧，都交控制台 */
      if (s_console_cb != NULL)
      {
        s_console_cb(LINK_SYNC0);
        s_console_cb(b);
      }
      s_state = RX_SYNC0;
    }
    break;

  case RX_HDR:
    s_hdr[s_hdr_cnt++] = b;
    if (s_hdr_cnt >= MSGBUS_HDR_LEN)
    {
      uint16_t len = (uint16_t)(s_hdr[6] | (s_hdr[7] << 8));

      if (len > MSGBUS_MSG_DATA_MAX)
      {
        s_stats.rx_bad++;
        s_state = RX_SYNC0;   /* 长度非法：丢帧重新找同步头 */
      }
      else
      {
        s_body_len = (uint16_t)(len + MSGBUS_CRC_LEN);
        s_body_cnt = 0;
        s_state = RX_BODY;
      }
    }
    break;

  case RX_BODY:
    s_body[s_body_cnt++] = b;
    if (s_body_cnt >= s_body_len)
    {
      uint16_t len      = (uint16_t)(s_body_len - MSGBUS_CRC_LEN);
      uint16_t crc_recv = (uint16_t)(s_body[len] | (s_body[len + 1] << 8));
      uint16_t crc_calc;

      /* CRC 覆盖帧头 + payload：帧头在 s_hdr，payload 在 s_body */
      crc_calc = crc16_ccitt(s_hdr, MSGBUS_HDR_LEN);
      if (len > 0)
      {
        crc_calc = crc16_ccitt_append(crc_calc, s_body, len);
      }

      if (crc_calc == crc_recv)
      {
        frame_handle(s_hdr, s_body, len);
      }
      else
      {
        s_stats.rx_bad++;
      }
      s_state = RX_SYNC0;
    }
    break;

  default:
    s_state = RX_SYNC0;
    break;
  }
}

/* ---- 心跳 + 链路状态 ---- */

static void hb_send(void)
{
  link_wire_send(MSGBUS_ADDR(MSGBUS_LINK_PEER_BOARD, 0),
                 MSGBUS_LOCAL_ADDR(0), MSGBUS_CMD_HB, 0, NULL, 0);
  s_stats.hb_tx++;
}

static void link_state_poll(uint32_t now)
{
  /* 首次轮询才初始化计时起点：init 在调度器启动前执行，osal_tick_get()
   * 的时基（HAL tick）和任务运行后的时基（RTOS tick）可能不一致，
   * 在 init 里取时间会因时基切换造成无符号回绕，误判"链路丢失" */
  if (!s_timer_started)
  {
    s_last_rx_ms   = now;
    s_timer_started = 1;
    return;   /* 上电宽限期从任务跑起来才开始算 */
  }
  if (s_link_up && (now - s_last_rx_ms) > MSGBUS_LINK_HB_TIMEOUT_MS)
  {
    s_link_up = 0;
    BSP_RECORD_WARN("link: peer board 0x%02X lost (no frame %u ms)",
                    MSGBUS_LINK_PEER_BOARD, MSGBUS_LINK_HB_TIMEOUT_MS);
  }
  else if (!s_link_up && (now - s_last_rx_ms) <= MSGBUS_LINK_HB_TIMEOUT_MS)
  {
    s_link_up = 1;
    BSP_RECORD_INFO("link: peer board 0x%02X online", MSGBUS_LINK_PEER_BOARD);
  }
}

/* ---- 统计 ---- */

void msgbus_link_uart_stats(void)
{
  BSP_RECORD_INFO("link: tx %luB/%luF rx %luB/%luF bad %luF ack %lu fail %lu hb %lu/%lu %s",
                  (unsigned long)s_stats.tx_bytes, (unsigned long)s_stats.tx_frames,
                  (unsigned long)s_stats.rx_bytes, (unsigned long)s_stats.rx_frames,
                  (unsigned long)s_stats.rx_bad,
                  (unsigned long)s_stats.ack_rx,
                  (unsigned long)s_stats.tx_fail,
                  (unsigned long)s_stats.hb_tx, (unsigned long)s_stats.hb_rx,
                  s_link_up ? "UP" : "DOWN");
}

/* ---- 链路任务 ---- */

static void link_task(void *arg)
{
  static uint8_t buf[PRODUCT_UART_RX_RB_SIZE];   /* 静态：不占任务栈 */
  uint32_t last_hb    = osal_tick_get();
  uint32_t last_stats = osal_tick_get();
  (void)arg;

  while (1)
  {
    uint32_t t0 = osal_tick_get();

    int32_t n = bsp_device_read("uart1", 0, buf, sizeof(buf));

    for (int32_t i = 0; i < n; i++)
    {
      rx_feed(buf[i]);
    }

    retry_poll(t0);
    link_state_poll(t0);

    if ((t0 - last_hb) >= MSGBUS_LINK_HB_PERIOD_MS)
    {
      hb_send();
      last_hb = t0;
    }
    if ((t0 - last_stats) >= LINK_STATS_PERIOD_MS)
    {
      msgbus_link_uart_stats();
      last_stats = t0;
    }

    /* 固定周期唤醒：扣掉本轮处理耗时，只睡剩余时间 */
    {
      uint32_t elapsed = osal_tick_get() - t0;
      if (elapsed < LINK_POLL_MS)
      {
        osal_delay_ms(LINK_POLL_MS - elapsed);
      }
    }
  }
}

/* ---- 自动初始化（level 3 SERVICE）：依赖设备层已就绪；
 * 只操作静态表 + open 设备 + 建任务，与 msgbus_init 同层无序要求 ---- */
static int msgbus_link_uart_init(void)
{
  bsp_device_open("uart1");
  msgbus_register(MSGBUS_EP_UART, link_tx);
  msgbus_route_add(MSGBUS_LINK_PEER_BOARD, MSGBUS_EP_UART);
  osal_task_create("mlink", link_task, NULL, LINK_TASK_STACK, LINK_TASK_PRIO);
  return 0;
}
BSP_SERVICE_INIT(msgbus_link_uart_init);
