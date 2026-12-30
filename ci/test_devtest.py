#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""用合成帧和模拟时钟回归 IPC 自检，不打开真实设备。"""
from collections import deque
from contextlib import redirect_stderr, redirect_stdout
import importlib.util
import io
from pathlib import Path
import struct
import unittest
from unittest.mock import Mock, patch

SCRIPT = Path(__file__).resolve().parents[1] / "scripts" / "zt9612-devtest.py"
spec = importlib.util.spec_from_file_location("devtest", SCRIPT)
dev = importlib.util.module_from_spec(spec)
spec.loader.exec_module(dev)


def reply(mid, payload, typ=0x0100):
    return struct.pack("<4s6H", b"WLAN", 8 + len(payload), typ, mid, 4, 0, len(payload)) + payload


VERSION = reply(5, bytes(32))
MAC = reply(0x0101, b"\x00ABCDEF")
EVENT = reply(5, bytes(32), typ=0x0300)


class Device:
    """每次写入后才把对应的帧放入队列，未安排应答时模拟超时。"""

    def __init__(self, *responses, pending=()):
        self.responses = iter(responses)
        self.pending = deque(pending)
        self.writes = []
        self.now = 0.0
        self.os = Mock(O_RDWR=2, O_NONBLOCK=2048)
        self.os.open.return_value = 7
        self.os.read.side_effect = self.read
        self.os.write.side_effect = self.write

    def write(self, fd, request):
        self.writes.append(request)
        self.pending.extend(next(self.responses))
        return len(request)

    def read(self, fd, size):
        if not self.pending:
            raise BlockingIOError
        item = self.pending.popleft()
        if isinstance(item, Exception):
            raise item
        return item

    def select(self, readers, writers, errors, timeout):
        self.now += min(0.01, timeout) if self.pending else timeout
        return (readers if self.pending else [], [], [])

    def sleep(self, seconds):
        self.now += seconds

    def run(self, seconds=0):
        output = io.StringIO()
        clock = Mock(monotonic=lambda: self.now, sleep=self.sleep)
        with patch.object(dev, "os", self.os), patch.object(dev, "time", clock), \
                patch.object(dev, "select", Mock(select=self.select)), \
                patch.object(dev.sys, "platform", "linux"), \
                patch.object(dev.sys, "argv", [str(SCRIPT), "--execute", "--seconds", str(seconds)]), \
                redirect_stdout(output), redirect_stderr(output):
            rc = dev.main()
        self.os.open.assert_called_once_with("/dev/zt9612", 2 | 2048)
        self.os.close.assert_called_once_with(7)
        return rc, output.getvalue()


class Devtest(unittest.TestCase):
    def test_default_dry_run(self):
        output = io.StringIO()
        with patch.object(dev, "os") as os, redirect_stdout(output), \
                patch.object(dev.sys, "argv", [str(SCRIPT), "--seconds", "20"]):
            self.assertEqual(dev.main(), 0)
        os.open.assert_not_called()
        self.assertIn("仅预演", output.getvalue())
        self.assertNotIn("往返成功", output.getvalue())

    def test_success(self):
        d = Device([EVENT, reply(0x0200, b""), BlockingIOError(), VERSION],
                   [MAC + b"\x00"], pending=[EVENT])
        rc, log = d.run()
        self.assertEqual(rc, 0, log)
        self.assertEqual(d.writes, [bytes.fromhex("574c414e080000010400000064000000"),
                                    bytes.fromhex("574c414e09000001000100006400010000")])
        self.assertIn("往返成功 2/2", log)
        self.assertNotIn(b"ABCDEF".hex(), log.lower())
        self.assertNotIn("ABCDEF", log)

    def test_pending_confirmation(self):
        d = Device(pending=[VERSION])
        self.assertEqual(d.run()[0], 1)
        self.assertFalse(d.writes)

    def test_timeout_stops_requests(self):
        d = Device([EVENT, reply(0x0101, bytes(7))])
        rc, log = d.run(20)
        self.assertEqual(rc, 1)
        self.assertIn("超时", log)
        self.assertEqual(len(d.writes), 1)
        self.assertAlmostEqual(d.now, 3.0)

    def test_event_stream_cannot_extend_deadline(self):
        d = Device([EVENT] * 310 + [VERSION])
        self.assertEqual(d.run()[0], 1)
        self.assertAlmostEqual(d.now, 3.0)
        self.assertEqual(len(d.writes), 1)

    def test_bad_confirmation_stops_immediately(self):
        for bad in (b"WLAN", b"XXXX" + VERSION[4:], VERSION[:-1],
                    VERSION[:4] + b"\x07\x00" + VERSION[6:],
                    VERSION[:10] + bytes(2) + VERSION[12:],
                    VERSION[:14] + bytes(2) + VERSION[16:],
                    reply(5, bytes(31)), reply(5, bytes(33))):
            with self.subTest(frame=bad):
                d = Device([bad, VERSION])
                rc, log = d.run(20)
                self.assertEqual(rc, 1)
                self.assertIn("往返成功 0/2", log)
                self.assertEqual(len(d.writes), 1)
                self.assertEqual(len(d.pending), 1)

    def test_mac_failure_skips_stability(self):
        for bad in (reply(0x0101, bytes(6)), reply(0x0101, b"\x01ABCDEF")):
            d = Device([VERSION], [bad])
            rc, log = d.run(20)
            self.assertEqual(rc, 1)
            self.assertIn("往返成功 1/2", log)
            self.assertEqual(len(d.writes), 2)

    def test_short_write(self):
        d = Device()
        d.os.write.side_effect = None
        d.os.write.return_value = 3
        self.assertEqual(d.run()[0], 1)
        d.os.write.assert_called_once()

    def test_disconnect(self):
        for error in (b"", OSError("设备断开")):
            d = Device([error])
            self.assertEqual(d.run()[0], 1)
            self.assertEqual(len(d.writes), 1)

    def test_stability_timeout(self):
        d = Device([VERSION], [MAC], [VERSION], [])
        rc, log = d.run(20)
        self.assertEqual(rc, 1)
        self.assertIn("往返成功 2/2", log)
        self.assertIn("稳定性：1/2", log)
        self.assertEqual(len(d.writes), 4)

    def test_stability_success(self):
        for seconds, count in ((1, 1), (6, 2), (20, 4)):
            d = Device([VERSION], [MAC], *([[VERSION]] * count))
            rc, log = d.run(seconds)
            self.assertEqual(rc, 0, log)
            self.assertIn(f"稳定性：{count}/{count}", log)
            self.assertAlmostEqual(d.now, seconds + 0.03)


if __name__ == "__main__":
    unittest.main()
