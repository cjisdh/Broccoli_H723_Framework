#include "ring_buf.h"

void ring_buf_init(ring_buf_t *rb, uint8_t *mem, uint32_t size)
{
  rb->buf  = mem;
  rb->size = size;
  rb->head = 0;
  rb->tail = 0;
}

uint32_t ring_buf_count(const ring_buf_t *rb)
{
  if (rb->head >= rb->tail)
    return rb->head - rb->tail;
  return rb->size - rb->tail + rb->head;
}

uint32_t ring_buf_write(ring_buf_t *rb, const uint8_t *data, uint32_t len)
{
  uint32_t written = 0;
  while (written < len)
  {
    uint32_t next = (rb->head + 1) % rb->size;
    if (next == rb->tail) break;   /* 满 */
    rb->buf[rb->head] = data[written++];
    rb->head = next;
  }
  return written;
}

uint32_t ring_buf_read(ring_buf_t *rb, uint8_t *data, uint32_t max_len)
{
  uint32_t n = 0;
  while (n < max_len && rb->tail != rb->head)
  {
    data[n++] = rb->buf[rb->tail];
    rb->tail = (rb->tail + 1) % rb->size;
  }
  return n;
}
