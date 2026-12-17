#ifndef __CRC16_H
#define __CRC16_H

#include <stdint.h>

/**
 * CRC16-CCITT（多项式 0x1021，初值 0xFFFF）
 * 位计算实现：消息短小（<=64B），550MHz 下开销可忽略；
 * 以后数据量大再换 256 项查表版（接口不变）。
 *
 * 分段数据（如帧头和 payload 不在连续内存）用 append 版：
 *   crc = crc16_ccitt(hdr, hdr_len);
 *   crc = crc16_ccitt_append(crc, payload, len);
 */
uint16_t crc16_ccitt(const void *data, uint32_t len);
uint16_t crc16_ccitt_append(uint16_t crc, const void *data, uint32_t len);

#endif /* __CRC16_H */
