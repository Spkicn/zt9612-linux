#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""抽取扫描许可策略与真实 hw_scan 回调，用小型合成请求验证快照门控。"""
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
FUNCTIONS = (
    "zt_scan_probe_request_mode",
    "zt_scan_probe_channel_ok",
    "zt_mac_hw_scan",
)


def extract_function(source: str, name: str) -> str:
    match = re.search(
        r"^static (?:int|void|bool|u8) " + re.escape(name)
        + r"\([^;]+?\n\{.*?^\}", source, re.M | re.S)
    if not match:
        raise ValueError(f"需更新测试，找不到函数 {name} 的定义")
    return match[0]


def main() -> None:
    source = (ROOT / "driver/zt9612.c").read_text(encoding="utf-8")
    work = extract_function(source, "zt_scan_work")
    required = (
        "u8 probe_mode;",
        "probe_mode = READ_ONCE(z->scan_probe_mode);",
        "if (probe_mode) {",
        "if (!zt_scan_probe_channel_ok(ch))",
        "WRITE_ONCE(z->scan_probe_mode, 0);",
    )
    missing = [text for text in required if text not in work]
    if missing or "if (scan_probe)" in work or "scan_probe == 1" in work:
        raise ValueError("zt_scan_work 未只消费本次扫描的探测许可快照")
    with tempfile.TemporaryDirectory(prefix="zt-scan-probe-") as tmp:
        directory = Path(tmp)
        functions = [extract_function(source, name) for name in FUNCTIONS]
        (directory / "scan_probe_mode.inc").write_text(
            "\n\n".join(functions) + "\n", encoding="utf-8")
        exe = directory / "scan_probe_mode_test"
        subprocess.run(
            ["gcc", "-std=gnu11", "-Wall", "-Wextra", "-Werror", "-O2",
             "-I", str(directory), str(ROOT / "ci/scan_probe_mode_test.c"),
             "-o", str(exe)], check=True)
        subprocess.run([str(exe)], check=True, timeout=10)


if __name__ == "__main__":
    main()
