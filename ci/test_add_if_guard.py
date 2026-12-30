#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""抽取真实的 IPC 初始化函数，用合成帧验证 add_if_guard；无需设备或内核头文件。"""
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
FUNCTIONS = ("zt_check_add_if_cfm", "zt_recv", "zt_cmd", "zt_run_init")


def extract_function(source: str, name: str) -> str:
    match = re.search(
        r"^static (?:int|void) " + name + r"\([^;]+?\n\{.*?^\}",
        source, re.M | re.S)
    if not match:
        raise ValueError(f"需更新测试，找不到 {name} 的定义")
    return match[0]


def build(directory: Path) -> Path:
    source = (ROOT / "driver/zt9612.c").read_text(encoding="utf-8")
    constants = re.findall(
        r"^#define (?:ZT_RX_BUF_SIZE|HB_INTERVAL_MS|T_IPC)\s+\S+", source, re.M)
    if len(constants) != 3:
        raise ValueError("需更新测试，找不到长度、心跳或 T_IPC 常量")
    functions = [extract_function(source, name) for name in FUNCTIONS]
    (directory / "add_if_guard.inc").write_text(
        "\n".join(constants + functions), encoding="utf-8")
    exe = directory / "add_if_guard_test"
    subprocess.run(["gcc", "-std=gnu11", "-Wall", "-Wextra", "-Werror",
                    "-I", str(directory),
                    str(ROOT / "ci/add_if_guard_test.c"), "-o", str(exe)], check=True)
    return exe


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run([str(build(Path(tmp)))], check=True, timeout=10)
