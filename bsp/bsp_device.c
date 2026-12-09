/**
 * @file bsp_device.c
 * @brief 设备框架核心：链接期注册表的遍历与统一调用入口
 *
 * 注册表原理：
 *   各设备文件用 BSP_DEVICE_REGISTER 把自己的 bsp_device_t 放进
 *   .bsp_device_b 段。下面两个哨兵分别放在 .bsp_device_a / .bsp_device_z，
 *   分散加载文件（h723_flash.sct）保证三段按 哨兵 -> 设备们 -> 哨兵
 *   的顺序连续排布，于是 [&first + 1, &last) 就是全部注册设备。
 *   —— 即 Linux __initcall / RT-Thread auto-init 的同款机制。
 */
#include "bsp_device.h"
#include <string.h>

/* 头尾哨兵（名字固定为 NULL，不参与查找）。
 * 段名用 _a/_z 后缀而非 .first/.last：armlink 会把 .first 解析成
 * 段名+属性修饰符导致匹配混乱，下划线后缀最稳妥。 */
__attribute__((used, section(".bsp_device_a")))
static const bsp_device_t _bsp_device_first = {0};

__attribute__((used, section(".bsp_device_z")))
static const bsp_device_t _bsp_device_last = {0};

const bsp_device_t *bsp_device_find(const char *name)
{
  const bsp_device_t *d;

  if (name == NULL)
  {
    return NULL;
  }

  for (d = &_bsp_device_first + 1; d < &_bsp_device_last; d++)
  {
    if (d->name != NULL && strcmp(d->name, name) == 0)
    {
      return d;
    }
  }
  return NULL;
}

int32_t bsp_device_init(const char *name)
{
  const bsp_device_t *d = bsp_device_find(name);
  if (d == NULL)         return -1;   /* 设备不存在 */
  if (d->init == NULL)   return 0;    /* 无需硬件初始化 */
  return d->init(d);
}

int32_t bsp_device_open(const char *name)
{
  const bsp_device_t *d = bsp_device_find(name);
  if (d == NULL)         return -1;   /* 设备不存在 */
  if (d->open == NULL)   return 0;    /* 无需使能 */
  return d->open(d);
}

int32_t bsp_device_close(const char *name)
{
  const bsp_device_t *d = bsp_device_find(name);
  if (d == NULL)         return -1;
  if (d->close == NULL)  return 0;
  return d->close(d);
}

int32_t bsp_device_read(const char *name, uint32_t pos, void *buf, uint32_t size)
{
  const bsp_device_t *d = bsp_device_find(name);
  if (d == NULL)         return -1;
  if (d->read == NULL)   return -2;   /* 该设备不支持读 */
  return d->read(d, pos, buf, size);
}

int32_t bsp_device_write(const char *name, uint32_t pos, const void *buf, uint32_t size)
{
  const bsp_device_t *d = bsp_device_find(name);
  if (d == NULL)         return -1;
  if (d->write == NULL)  return -2;
  return d->write(d, pos, buf, size);
}

int32_t bsp_device_control(const char *name, uint32_t cmd, void *arg)
{
  const bsp_device_t *d = bsp_device_find(name);
  if (d == NULL)         return -1;
  if (d->control == NULL) return -2;
  return d->control(d, cmd, arg);
}
