#ifndef __RING_BUF_H
#define __RING_BUF_H

#include <stdint.h>

/* 轻量环形缓冲区（单写者-单读者无锁，如 UART 中断写、主循环读） */
typedef struct
{
  uint8_t  *buf;
  uint32_t  size;
  volatile uint32_t head;   /* 写位置 */
  volatile uint32_t tail;   /* 读位置 */
} ring_buf_t;

void     ring_buf_init(ring_buf_t *rb, uint8_t *mem, uint32_t size);
uint32_t ring_buf_write(ring_buf_t *rb, const uint8_t *data, uint32_t len);
uint32_t ring_buf_read(ring_buf_t *rb, uint8_t *data, uint32_t max_len);
uint32_t ring_buf_count(const ring_buf_t *rb);

#endif
