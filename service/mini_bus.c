#include "mini_bus.h"
#include <stddef.h>

#define BUS_MAX_SUBS_PER_TOPIC   8

static bus_cb_t sub_table[BUS_TOPIC_MAX][BUS_MAX_SUBS_PER_TOPIC];

int32_t bus_subscribe(bus_topic_t topic, bus_cb_t cb)
{
  if (topic >= BUS_TOPIC_MAX || cb == NULL) return -1;

  for (int i = 0; i < BUS_MAX_SUBS_PER_TOPIC; i++)
  {
    if (sub_table[topic][i] == NULL)
    {
      sub_table[topic][i] = cb;
      return 0;
    }
  }
  return -1;   /* 订阅者已满 */
}

int32_t bus_publish(bus_topic_t topic, const void *data, uint16_t len)
{
  if (topic >= BUS_TOPIC_MAX) return -1;

  int32_t delivered = 0;
  for (int i = 0; i < BUS_MAX_SUBS_PER_TOPIC; i++)
  {
    if (sub_table[topic][i] != NULL)
    {
      sub_table[topic][i](topic, data, len);
      delivered++;
    }
  }
  return delivered;
}
