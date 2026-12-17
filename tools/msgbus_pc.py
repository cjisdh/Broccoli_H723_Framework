#!/usr/bin/env python3
"""msgbus UART 链路层 PC 测试脚本（模拟对端板）

用法：  python msgbus_pc.py COM5          （Windows）
        python msgbus_pc.py /dev/ttyUSB0  （Linux）

功能：
  - 每 2s 发心跳帧（板子上 link 状态会显示 UP）
  - 每 5s 发一帧 NEED_ACK 的可靠消息给板子的 COMM 端点
    （板子日志应出现 "rx from board 0x02 ..."，本脚本应收到 ACK）
  - 收到的帧解码打印；串口上的裸字节（板子日志）原样打印

帧格式（小端）：
  [0xAA][0x55][dst_ep][dst_board][src_ep][src_board][cmd][ctrl]
  [len_lo][len_hi][payload...][crc16_lo][crc16_hi]
  CRC16-CCITT（0x1021，初值 0xFFFF）覆盖帧头 + payload
"""

import sys
import threading
import time

try:
    import serial
except ImportError:
    sys.exit("需要 pyserial：pip install pyserial")

SYNC = b"\xAA\x55"
LOCAL_BOARD = 0x02   # PC 模拟板 0x02
PEER_BOARD = 0x01    # 板子是 0x01（MSGBUS_LOCAL_BOARD_ID 默认值）
EP_COMM = 10         # MSGBUS_EP_COMM 在端点表里的序号
CMD_DATA, CMD_HB = 0x00, 0x01
CTRL_NEED_ACK, CTRL_ACK = 0x01, 0x02


def crc16(data, crc=0xFFFF):
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


def pack(dst, src, cmd, ctrl, payload=b""):
    hdr = bytes([dst & 0xFF, dst >> 8, src & 0xFF, src >> 8,
                 cmd, ctrl, len(payload) & 0xFF, len(payload) >> 8])
    crc = crc16(hdr + payload)
    return SYNC + hdr + payload + bytes([crc & 0xFF, crc >> 8])


def addr(board, ep):
    return (board << 8) | ep


seq = 0


def send_reliable(ser, payload):
    global seq
    seq = (seq + 1) & 0x0F
    ser.write(pack(addr(PEER_BOARD, EP_COMM), addr(LOCAL_BOARD, EP_COMM),
                   CMD_DATA, CTRL_NEED_ACK | (seq << 4), payload))
    print(f"[tx] reliable seq={seq} payload={payload!r}")


def rx_loop(ser):
    buf = b""
    while True:
        buf += ser.read(ser.in_waiting or 1)
        while True:
            i = buf.find(SYNC)
            if i < 0:                       # 没有同步头：全是日志等裸字节
                if buf:
                    sys.stdout.write(buf.decode(errors="replace"))
                    buf = b""
                break
            if i > 0:                       # 同步头之前的裸字节
                sys.stdout.write(buf[:i].decode(errors="replace"))
                buf = buf[i:]
            if len(buf) < 10:               # 同步头 2 + 帧头 8
                break
            ln = buf[8] | (buf[9] << 8)
            flen = 2 + 8 + ln + 2
            if len(buf) < flen:             # 半包，等下次
                break
            frame, buf = buf[:flen], buf[flen:]
            body = frame[2:]
            if crc16(body[:-2]) != (body[-2] | body[-1] << 8):
                print("[rx] bad crc, dropped")
                continue
            dst, src = body[0] | body[1] << 8, body[2] | body[3] << 8
            cmd, ctrl, payload = body[4], body[5], body[10:-2]
            if ctrl & CTRL_ACK:
                print(f"[rx] ACK seq={ctrl >> 4}")
            elif cmd == CMD_HB:
                print("[rx] heartbeat")
            else:
                print(f"[rx] from board 0x{src >> 8:02X} ep {src & 0xFF} "
                      f"cmd 0x{cmd:02X} len {ln}: {payload!r}")
                if ctrl & CTRL_NEED_ACK:    # 对方要可靠传输：回 ACK
                    ser.write(pack(src, dst, cmd,
                                   CTRL_ACK | (ctrl & 0xF0)))


def main():
    port = sys.argv[1] if len(sys.argv) > 1 else "COM5"
    ser = serial.Serial(port, 115200, timeout=0.1)
    print(f"opened {port} @115200, local board 0x{LOCAL_BOARD:02X}")

    threading.Thread(target=rx_loop, args=(ser,), daemon=True).start()
    t_hb = t_msg = time.monotonic()
    while True:
        time.sleep(0.2)
        now = time.monotonic()
        if now - t_hb >= 2:
            ser.write(pack(addr(PEER_BOARD, 0), addr(LOCAL_BOARD, 0), CMD_HB, 0))
            t_hb = now
        if now - t_msg >= 5:
            send_reliable(ser, f"hello {int(now)}".encode())
            t_msg = now


if __name__ == "__main__":
    main()
