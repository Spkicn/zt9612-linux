#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""提取驱动实际的 M1 函数，配合模拟 USB 与合成固件运行，无需设备和内核头文件。"""
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def build(directory):
    source = (ROOT / "driver/zt9612.c").read_text(encoding="utf-8")
    constants = re.findall(
        r"^#define (?:ZT_BLOCK_SIZE|SETTINGS_ADDR|MAX_FRAME|ZT_MAGIC|T_IPC|T_FW_\w+|SUB_FW_\w+|SUB_RUN)\s+\S+",
        source, re.M)
    functions = []
    for name in ("zt_xor16", "zt_send", "zt_check_fw_ack", "zt_wait_fw_ack",
                 "zt_write_blocks", "zt_boot"):
        match = re.search(r"^static (?:int|u16) " + name + r"\([^;]+?\n\{.*?^\}",
                          source, re.M | re.S)
        if not match:
            raise ValueError(f"需更新测试，找不到 {name} 的定义")
        functions.append(match[0])
    (directory / "m1.inc").write_text("\n".join(constants + functions), encoding="utf-8")
    exe = directory / "m1-test.exe"
    subprocess.run(["gcc", "-std=c11", "-Wall", "-Werror", "-I", str(directory),
                    str(ROOT / "ci/fw_guard_test.c"), "-o", str(exe)], check=True)
    return exe


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run([str(build(Path(tmp)))], check=True, timeout=10)
