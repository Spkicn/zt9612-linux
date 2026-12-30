#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""在已有主固件旁准备已知的 ZT9612U 配置块，不访问设备，不覆盖文件。"""
import argparse
from hashlib import sha256
from pathlib import Path
import sys

FW_SHA = "8562003c3558c7f608d5ff926d368d6de021c1ae12ac833978ea7c4e5a9ebe2d"
SET_SHA = "58c2d73a4d2a1c1eb10a606a6e0bf6a201fb8f288fce1cbe0ce5364f7271fb46"


def prepare(directory):
    fw = directory / "zt9612_fw.bin"
    target = directory / "zt9612_settings.bin"
    if fw.stat().st_size != 219076 or sha256(fw.read_bytes()).hexdigest() != FW_SHA:
        raise ValueError("主固件与已验证的版本不符，未生成配置块")
    data = b"\x01" + bytes(211)
    if sha256(data).hexdigest() != SET_SHA:
        raise ValueError("配置块自检失败，未写入")
    try:
        with target.open("xb") as stream:
            stream.write(data)
    except FileExistsError:
        if target.is_symlink() or not target.is_file() or target.stat().st_size != len(data):
            raise ValueError("已有配置块路径或大小异常，未覆盖")
        if target.read_bytes() != data:
            raise ValueError("已有配置块内容不同，未覆盖")
        print("已有配置块校验通过，未改动")
    else:
        print(f"已生成 {target}（212 字节），SHA-256 {SET_SHA}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, help="存放 zt9612_fw.bin 的本地目录")
    try:
        prepare(parser.parse_args().directory)
    except (OSError, ValueError) as error:
        sys.exit(f"准备失败：{error}")
