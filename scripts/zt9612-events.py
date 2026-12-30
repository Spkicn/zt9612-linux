#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""从单次启动的 dmesg 或 journalctl 中提取 ZT9612 事件。只输出已知字段，不回显日志原文。"""
import argparse
from contextlib import nullcontext
import os
from pathlib import Path
import re
import sys

LINE = re.compile(
    r"^(?:<\d+>)?\s*\[\s*(\d+(?:\.\d+)?)\]\s+"
    r"(?:kernel: \s*)?(usb|zt9612) (\d+-\d+(?:\.\d+)*)(?::\d+\.\d+)?: (.*)"
)
DEVICE = re.compile(r"idVendor=350b,\s*idProduct=(9612|f179)\b", re.I)
# bss_info 在多种配置变更时出现，只取关联状态，不输出地址或关联编号。
ASSOC = re.compile(r"bss_info: changed=(?:0x[0-9a-f]+|0) assoc=([01]) aid=")
CHANNEL_FAILURE = re.compile(r"scan: 切换信道 [0-9]+ 无 CFM")
TX = re.compile(r"tx(?:\((?:agg|raw)\))?: bulk OUT (?:失败|failed) \((-\d+)\)"
                r"( ep=\d+ sent=\d+/\d+ scan=[01] hb_age_ms=\d+)?")
FAILURE = re.compile(r"(bulk OUT failed \(|firmware boot failed: |init sequence failed: )(-\d+)\b")
FAILURE_LABELS = {
    "bulk OUT failed (": "控制传输失败",
    "firmware boot failed: ": "固件启动失败",
    "init sequence failed: ": "IPC 初始化失败",
}
EVENTS = {
    "probing 350b:9612": "开始探测",
    "firmware: pid=": "主固件已读取",
    "  wrote addr=": "固件分段已写入",
    "RUN (": "准备运行固件",
    "hello ack timeout": "固件握手超时",
    "hello ack: yes": "固件握手收到应答",
    "firmware loaded": "固件装载完成",
    "no settings firmware, skipping": "缺少配置块",
    "M1+M2 done": "初始化结束",
    "scan: 开始": "扫描开始",
    "scan: 前置序列失败": "扫描前置失败",
    "scan: 结束（完成）": "扫描完成",
    "scan: 结束（中止）": "扫描中止",
    "scan: 工作信道": "工作信道收到确认",
    "scan: 恢复工作信道失败": "恢复工作信道失败",
    "scan: timeout waiting for cfm": "等待确认超时",
    "bulk OUT failed": "控制传输失败",
}


FW_PARTS = {"image": "主固件", "settings": "配置块"}
FW_STEPS = {"0": "握手", "2": "普通块", "3": "末块", "5": "运行"}


def firmware_event(msg):
    if msg == "fw notify: timeout":
        return "等待固件启动通知超时"
    ready = re.fullmatch(r"fw ready: unexpected reply \(try ([1-3])\)", msg)
    if ready:
        return f"固件握手应答异常 第{ready[1]}次"
    out = re.fullmatch(r"fw out: sub=([0235]) sent=([0-9]+)/([1-9][0-9]*) err=(-[0-9]+)", msg)
    if out:
        return f"固件写入失败 {FW_STEPS[out[1]]} sent={out[2]}/{out[3]} {out[4]}"
    block = re.fullmatch(r"fw block: part=(image|settings) block=([1-9][0-9]*)/([1-9][0-9]*) err=(-[0-9]+)", msg)
    if block:
        return f"{FW_PARTS[block[1]]} 写入失败 第{block[2]}/{block[3]}块 {block[4]}"
    ack = re.fullmatch(r"fw ack: part=(image|settings) err=(-[0-9]+)", msg)
    if ack:
        return f"{FW_PARTS[ack[1]]} 分段确认失败 {ack[2]}"
    return None


def events(lines):
    ports = {}
    present = set()
    for line in lines:
        match = LINE.match(line)
        if not match:
            continue
        stamp, driver, port, msg = match.groups()
        if driver == "usb":
            if msg.startswith("New USB device found"):
                device = DEVICE.search(msg)
                if not device:
                    present.discard(port)
                    continue
                present.add(port)
                event = "枚举 350b:" + device[1].lower()
            elif msg.startswith("USB disconnect") and port in present:
                present.remove(port)
                event = "USB 断开"
            else:
                continue
        else:
            present.add(port)
            tx = TX.match(msg)
            failure = FAILURE.match(msg)
            assoc = ASSOC.match(msg)
            if assoc:
                event = "已关联" if assoc[1] == "1" else "未关联"
            elif CHANNEL_FAILURE.fullmatch(msg.rstrip("\r\n")):
                event = "切频未收到确认"
            elif msg.startswith("fw "):
                event = firmware_event(msg.rstrip("\r\n"))
                if not event:
                    continue
            elif failure:
                event = f"{FAILURE_LABELS[failure[1]]} {failure[2]}"
            elif tx:
                event = "TX " + tx[1] + (tx[2] or "")
            else:
                event = next((label for prefix, label in EVENTS.items()
                              if msg.startswith(prefix)), None)
                if not event:
                    continue
        number = ports.setdefault(port, len(ports) + 1)
        yield f"{stamp}  端口{number}  {event}"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--save", type=Path, help="新建本地摘要文件并逐条同步到磁盘，不覆盖已有文件")
    args = parser.parse_args()
    count = 0
    try:
        with (args.save.open("x", encoding="utf-8") if args.save else nullcontext()) as output:
            for count, row in enumerate(events(sys.stdin), 1):
                if output is not None:
                    print(row, file=output, flush=True)
                    os.fsync(output.fileno())
                print(row, flush=True)
    except FileExistsError:
        sys.exit("摘要文件已存在，请指定新文件名。")
    except OSError as exc:
        sys.exit(f"事件读写失败：{exc}")
    if not count:
        sys.exit("未匹配到事件，请检查日志权限和启动秒数格式。")


if __name__ == "__main__":
    main()
