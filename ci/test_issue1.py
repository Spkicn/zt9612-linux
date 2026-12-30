#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""只用合成日志和临时文件检查断连排查工具。"""
import hashlib
import importlib.util
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

SCRIPTS = Path(__file__).resolve().parents[1] / "scripts"


def load(name):
    spec = importlib.util.spec_from_file_location(name, SCRIPTS / (name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


settings = load("prepare-settings")
events = load("zt9612-events").events


class Tools(unittest.TestCase):
    def test_scan_loss_before_usb_disconnect(self):
        lines = """[1] zt9612 3-1:1.0: bss_info: changed=0x1 assoc=1 aid=7 bssid=private
[2] zt9612 3-1:1.0: scan: 开始，2 个信道
[3] zt9612 3-1:1.0: bss_info: changed=0x1 assoc=0 aid=0 bssid=private
[4] zt9612 3-1:1.0: scan: timeout waiting for cfm 0x0011
[5] zt9612 3-1:1.0: scan: 切换信道 5180 无 CFM
[6] zt9612 3-1:1.0: scan: 结束（中止）tx=0
[7] usb 3-2: USB disconnect, device number 3
[8] usb 3-1: USB disconnect, device number 4
[9] usb 3-1: New USB device found, idVendor=350b, idProduct=9612"""
        self.assertEqual(list(events(lines.splitlines())), [
            "1  端口1  已关联", "2  端口1  扫描开始", "3  端口1  未关联",
            "4  端口1  等待确认超时", "5  端口1  切频未收到确认",
            "6  端口1  扫描中止", "8  端口1  USB 断开", "9  端口1  枚举 350b:9612",
        ])

    def test_association_snapshot_is_not_a_disconnect(self):
        messages = ["bss_info: changed=0x4 assoc=0 aid=0 bssid=private",
                    "bss_info: changed=0x4 assoc=10 aid=1 bssid=private",
                    "scan: 切换信道 5180 无 CFM private", "scan: 前置序列失败"]
        lines = [f"[{i}] kernel: zt9612 1-2:1.0: {msg}" for i, msg in enumerate(messages)]
        self.assertEqual(list(events(lines)), ["0  端口1  未关联", "3  端口1  扫描前置失败"])

    def test_ports_and_privacy(self):
        lines = """[ 1.0] zt9612 2-1.2:1.0: no settings firmware, skipping
[ 1.1] zt9612 2-1.2:1.0: tx: bulk OUT 失败 (-110) ep=5 sent=0/1024 scan=0 hb_age_ms=7000 private
[ 1.2] usb 2-9: USB disconnect, device number 7
[ 1.3] zt9612 2-1.2:1.0: tx: bulk OUT 失败 (-71)
[ 1.4] usb 2-1.2: USB disconnect, device number 1
[ 2.1] usb 2-1.2: New USB device found, idVendor=350b, idProduct=f179
[ 2.2] usb 2-1.3: New USB device found, idVendor=350b, idProduct=9612
[ 2.3] usb 2-1.2: USB disconnect, device number 2
[ 2.4] usb 2-1.2: New USB device found, idVendor=350b, idProduct=9612
[ 3.0] zt9612 2-1.2:1.0: bss_info: private
[ 3.1] zt9612 2-1.2:1.0: scan: 工作信道 2412 MHz 收到确认"""
        self.assertEqual(list(events(lines.splitlines())), [
            "1.0  端口1  缺少配置块",
            "1.1  端口1  TX -110 ep=5 sent=0/1024 scan=0 hb_age_ms=7000",
            "1.3  端口1  TX -71", "1.4  端口1  USB 断开",
            "2.1  端口1  枚举 350b:f179", "2.2  端口2  枚举 350b:9612",
            "2.3  端口1  USB 断开", "2.4  端口1  枚举 350b:9612",
            "3.1  端口1  工作信道收到确认",
        ])

    def test_boot_timeout_is_not_data_tx(self):
        messages = [
            "probing 350b:9612 (iface 0)", "hello ack timeout (try 1/3)",
            "hello ack: yes (try 2)", "bulk OUT failed (-110)",
            "firmware boot failed: -110 private", "firmware loaded",
            "init sequence failed: -71", "tx: bulk OUT 失败 (-110)",
        ]
        lines = [f"[{i}] zt9612 1-2:1.0: {msg}" for i, msg in enumerate(messages)]
        self.assertEqual([line.split("  ")[2] for line in events(lines)], [
            "开始探测", "固件握手超时", "固件握手收到应答", "控制传输失败 -110",
            "固件启动失败 -110", "固件装载完成", "IPC 初始化失败 -71", "TX -110",
        ])

    def test_firmware_diagnostics(self):
        messages = [
            "fw ready: unexpected reply (try 2)",
            "fw out: sub=0 sent=0/9 err=-110",
            "fw out: sub=2 sent=120/508 err=-121",
            "fw block: part=image block=73/449 err=-121",
            "fw out: sub=3 sent=0/236 err=-110",
            "fw block: part=settings block=1/1 err=-110",
            "fw ack: part=image err=-71", "fw ack: part=settings err=-5",
            "fw out: sub=5 sent=0/21 err=-110", "fw notify: timeout",
            "fw ack: part=private err=-5", "fw notify: timeout private",
            "fw out: sub=7 sent=1/2 err=-5", "fw ready: unexpected reply (try 4)",
            "fw block: part=image block=0/449 err=-121",
            "fw block: part=image block=2/449 err=-121 private",
        ]
        lines = [f"[{i}] kernel: zt9612 1-2:1.0: {msg}\n" for i, msg in enumerate(messages)]
        self.assertEqual([line.split("  ")[2] for line in events(lines)], [
            "固件握手应答异常 第2次", "固件写入失败 握手 sent=0/9 -110",
            "固件写入失败 普通块 sent=120/508 -121", "主固件 写入失败 第73/449块 -121",
            "固件写入失败 末块 sent=0/236 -110", "配置块 写入失败 第1/1块 -110",
            "主固件 分段确认失败 -71", "配置块 分段确认失败 -5",
            "固件写入失败 运行 sent=0/21 -110", "等待固件启动通知超时",
        ])

    def test_save_events(self):
        with tempfile.TemporaryDirectory() as tmp:
            target = Path(tmp) / "events.txt"
            command = [sys.executable, "-X", "utf8", str(SCRIPTS / "zt9612-events.py"),
                       "--save", str(target)]
            data = ("[1] zt9612 1-2:1.0: firmware: pid=0x9612 private\n"
                    "[2] kernel: zt9612 1-2:1.0:   wrote addr=0x1234 private\n"
                    "[3] zt9612 1-2:1.0: RUN (1 sections)\n")
            result = subprocess.run(command, input=data, capture_output=True, encoding="utf-8",
                                    check=True, timeout=10)
            expected = "1  端口1  主固件已读取\n2  端口1  固件分段已写入\n3  端口1  准备运行固件\n"
            self.assertEqual(result.stdout, expected)
            self.assertEqual(target.read_text(encoding="utf-8"), expected)
            retry = subprocess.run(command, input=data, capture_output=True, encoding="utf-8",
                                   timeout=10)
            self.assertNotEqual(retry.returncode, 0)
            self.assertEqual(target.read_text(encoding="utf-8"), expected)

    def test_other_device(self):
        lines = ["[1] usb 1-1: New USB device found, idVendor=350b, idProduct=9611",
                 "[2] usb 1-1: USB disconnect, device number 1"]
        self.assertEqual(list(events(lines)), [])

    def test_settings(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            fw = bytes(219076)
            (root / "zt9612_fw.bin").write_bytes(fw)
            target = root / "zt9612_settings.bin"
            with self.assertRaises(ValueError):
                settings.prepare(root)
            self.assertFalse(target.exists())
            with patch.object(settings, "FW_SHA", hashlib.sha256(fw).hexdigest()):
                settings.prepare(root)
                self.assertEqual(hashlib.sha256(target.read_bytes()).hexdigest(), settings.SET_SHA)
                settings.prepare(root)
                target.write_bytes(bytes(212))
                with self.assertRaises(ValueError):
                    settings.prepare(root)
                self.assertEqual(target.read_bytes(), bytes(212))


if __name__ == "__main__":
    unittest.main()
