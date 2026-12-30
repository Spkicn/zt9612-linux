#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""ZT9612U /dev/zt9612 IPC 往返自测（M2 验收工具）

前提：驱动已加载，/dev/zt9612 存在。请在空闲时独占设备，避免与扫描争抢应答。
只依赖 Python 标准库，不需要 pyusb。

用法:
    python3 scripts/zt9612-devtest.py                       # 默认预演，不打开设备
    sudo python3 scripts/zt9612-devtest.py --execute         # 实际发送两条查询
    sudo python3 scripts/zt9612-devtest.py --execute --seconds 20  # 继续探测稳定性
"""
import argparse
import os
import select
import struct
import sys
import time

DEV = "/dev/zt9612"

T_IPC = 0x0100
# 请求编号、参数、确认编号、确认参数长度、说明。取 MAC 的应答以状态字节开头。
VERSION = (0x0004, b"", 0x0005, 32, "固件版本")
GET_MAC = (0x0100, b"\x00", 0x0101, 7, "取 MAC")


def frame(mid, params=b"", dest=0, src=100, typ=T_IPC):
    """构造一条 WLAN 帧：magic + hlen + type + lmac_msg"""
    msg = struct.pack("<HHHH", mid, dest, src, len(params)) + params
    return b"WLAN" + struct.pack("<HH", len(msg), typ) + msg


class ProbeError(Exception):
    """未取得有效确认，必须停止发送。"""


def read_ipc(fd):
    """非阻塞地读一帧。队列暂空返回 None，事件和数据帧返回空字节串。"""
    try:
        data = os.read(fd, 2048)
    except BlockingIOError:
        return None
    if not data:
        raise ProbeError("设备已断开")
    if len(data) < 8 or data[:4] != b"WLAN":
        raise ProbeError("WLAN 帧头无效")
    hlen, typ = struct.unpack_from("<HH", data, 4)
    if typ != T_IPC:
        return b""
    if hlen < 8 or 8 + hlen > len(data):
        raise ProbeError("IPC 帧长度异常")
    # USB 传输末尾可能有填充，只看 WLAN 头声明的消息。
    return data[8:8 + hlen]


def roundtrip(fd, test, timeout=3.0):
    mid, params, want, size, label = test
    # 打开设备不会清空接收队列。旧确认没有序号，不能用它证明本轮往返。
    end = time.monotonic() + 0.1
    while time.monotonic() < end:
        msg = read_ipc(fd)
        if msg is None:
            break
        if msg and struct.unpack_from("<H", msg)[0] == want:
            raise ProbeError(f"请求前已有旧确认 {want:#06x}，请检查并发访问")
    else:
        raise ProbeError("接收队列持续繁忙，请在空闲时自测")

    request = frame(mid, params)
    print(f"[{label}] -> {mid:#06x}，等待 {want:#06x}", flush=True)
    if os.write(fd, request) != len(request):
        raise ProbeError("请求写入不完整")

    end = time.monotonic() + timeout
    while True:
        remaining = end - time.monotonic()
        if remaining <= 0 or not select.select([fd], [], [], remaining)[0]:
            break
        # zt_poll 看到长度头即可唤醒，此时整帧可能还没入队。
        msg = read_ipc(fd)
        if time.monotonic() >= end:
            break
        if not msg:
            continue
        rmid, dest, src, plen = struct.unpack_from("<HHHH", msg)
        if rmid != want:
            continue
        if (dest, src) != (4, 0):
            raise ProbeError(f"确认 {want:#06x} 的任务编号异常")
        if plen != size or len(msg) != 8 + plen:
            raise ProbeError(f"确认 {want:#06x} 长度异常，声明 {plen}，实际 {len(msg)-8}，预期 {size}")
        if want == 0x0101 and msg[8]:
            raise ProbeError(f"取 MAC 失败，状态码 {msg[8]}")
        print(f"   <- {rmid:#06x} len={plen}")
        return
    raise ProbeError(f"等待 {want:#06x} 超时（{timeout:g} 秒）")


def run(fd, seconds):
    ok = 0
    try:
        for test in (VERSION, GET_MAC):
            roundtrip(fd, test)
            ok += 1
    finally:
        print(f"往返成功 {ok}/2")

    if seconds:
        start = time.monotonic()
        count = 0
        for tick in range(5, seconds + 5, 5):
            # 最后一个不足 5 秒的区间在指定时长结束时探测。
            due = start + min(tick, seconds)
            time.sleep(max(0, due - time.monotonic()))
            try:
                roundtrip(fd, VERSION, timeout=2.0)
            except (ProbeError, OSError):
                print(f"稳定性：{count}/{count + 1} 次有响应")
                raise
            count += 1
        print(f"稳定性：{count}/{count} 次有响应")


def main():
    ap = argparse.ArgumentParser(description="/dev/zt9612 IPC 往返自测")
    ap.add_argument("--execute", action="store_true",
                    help="打开设备并发送查询，默认只预演")
    ap.add_argument("--seconds", type=int, default=0,
                    help="基础自测后持续探测的秒数，每 5 秒和结束时检查一次")
    args = ap.parse_args()
    if args.seconds < 0:
        ap.error("--seconds 不能为负数")

    if not args.execute:
        print(f"仅预演，未打开 {DEV}。加 --execute 才会实际发送查询。")
        for mid, _, want, size, label in (VERSION, GET_MAC):
            print(f"[{label}] {mid:#06x} -> {want:#06x}，预期确认参数 {size} 字节")
        if args.seconds:
            print(f"基础自测通过后继续探测 {args.seconds} 秒，共 {(args.seconds + 4) // 5} 次版本查询")
        return 0
    if not sys.platform.startswith("linux"):
        print("实际自测需在 Linux 目标机上运行", file=sys.stderr)
        return 1

    try:
        fd = os.open(DEV, os.O_RDWR | os.O_NONBLOCK)
        try:
            run(fd, args.seconds)
        finally:
            os.close(fd)
    except FileNotFoundError:
        print(f"找不到 {DEV}，请检查驱动是否已加载及初始化日志", file=sys.stderr)
        return 1
    except (ProbeError, OSError) as exc:
        print(f"自测停止：{exc}。请保存内核日志，勿连续重试。", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
