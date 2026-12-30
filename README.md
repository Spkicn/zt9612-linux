# zt9612: ZT9612U USB Wi-Fi 6 网卡的 Linux 驱动

**简体中文** · [English](README.en.md)

[![编译](https://github.com/Spkicn/zt9612-linux/actions/workflows/build.yml/badge.svg)](https://github.com/Spkicn/zt9612-linux/actions/workflows/build.yml)
[![代码风格](https://github.com/Spkicn/zt9612-linux/actions/workflows/checkpatch.yml/badge.svg)](https://github.com/Spkicn/zt9612-linux/actions/workflows/checkpatch.yml)
[![许可证 GPL-2.0-only](https://img.shields.io/badge/License-GPL--2.0--only-blue.svg)](LICENSE)

这是为 ZTOP / ACEV100 平台独立实现的 Linux 客户端驱动。先运行 `lsusb -d 350b:`。
看到 `350b:9612` 可以继续安装，看到 `350b:f179` 请先按指南配置光盘模式切换。

**[安装指南](INSTALL.md) · [固件准备](firmware/README.md) · [掉线排查](TROUBLESHOOTING.md#issue1) · [常见问题](FAQ.md) · [参与维护](CONTRIBUTING.md)**

## 项目状态

最新发布 **0.3.2**。实机已验证客户端模式下的 2.4 GHz 和 5 GHz 扫描、WPA2-PSK 连接、
DHCP 和外网访问。默认由 mac80211 做软件加解密（`key_en=2`）。

| 遇到的现象 | 建议操作 |
|---|---|
| 扫描后掉线，USB 设备仍在 | 开发版可[对照测试扫描恢复](TROUBLESHOOTING.md#issue1)。默认关闭，缺确认时的中止逻辑已做离线回归，实际收包待验证 |
| 发送报错后设备消失又出现 | 保存同一端口首次错误到再次枚举的[事件摘要](TROUBLESHOOTING.md#issue1)。USB 循环断连仍未定因 |
| 插卡后一直没有无线接口 | 先核对[固件和启动日志](INSTALL.md#5-验收)。持续超时请停止重试，按[恢复步骤](TROUBLESHOOTING.md#recovery)处理 |

以上开发版改动尚未发布。其他变更和验证范围见[未发布记录](CHANGELOG.md#unreleased)。

### 实测性能

2026-10-05（r42/r42d）在另一台设备上逐字节核对 TCP 收包量，得到以下端到端吞吐。

| 频段 | 上传 | 下载 |
|---|---|---|
| 2.4 GHz | 6.5–7.5 Mbit/s | 未测 |
| 5 GHz | 12.7–14.9 Mbit/s | 18.5–20.4 Mbit/s |

`iw link` 显示的发送速率来自主机记账。评估性能时请绑定无线接口，用对端实际收到的数据量计算。

## 硬件与兼容性

需要 Linux 6.12 或更高版本和两份厂商固件。请核对[设备清单](supported-device-IDs)，同厂的 `350b:9101`、`350b:9611` 不适用。

| 项目 | 支持范围 |
|---|---|
| 模组 | 兆通微 ZT9612U V1.0，ACEV100，FCC ID `2BOBE-ZT9612UV10` |
| USB ID | `350b:f179` 为驱动光盘模式，切换到 `350b:9612` 后才能绑定驱动 |
| [自备固件](firmware/README.md) | `zt9612_fw.bin`（219,076 字节）和 `zt9612_settings.bin`（212 字节） |
| 实机验证 | Ubuntu 24.04 LTS，x86_64，`7.0.0-31-generic` 和 `7.0.0-34-generic` |
| CI 编译通过 | `6.12.112`、`6.14.11`、`6.16.12`、`6.17.0-1022-azure`。这些结果仅覆盖编译 |
| 功能限制 | WPA2-Enterprise 尚未验证。暂不支持 AP、监听模式、蓝牙和 80 MHz 带宽 |

## 安装与验收

首次安装请在 Linux 目标机上操作。建议先拔下网卡，等模块加载后再插入，避免错过固件接收窗口。
以下命令从仓库根目录执行，适用于已准备好固件的 Ubuntu 系统。

```bash
sudo apt install build-essential linux-headers-$(uname -r) usbutils usb-modeswitch mokutil openssl iw ethtool python3
sudo ./scripts/install-firmware.sh /path/to/firmware-dir
sudo ./scripts/setup-mode-switch.sh
sudo ./install-driver.sh
```

安装脚本会清空内核日志并尝试加载一次。启用 Secure Boot 时，请按提示完成
[MOK 注册和签名](INSTALL.md#secure-boot)后再继续。确认 `lsmod | grep zt9612` 有输出，再插入网卡，等待约 7 秒。

```bash
sudo dmesg | grep zt9612 | tail -30     # 查找 firmware loaded 和 M1+M2 done
sudo python3 scripts/zt9612-devtest.py --execute  # 期望「往返成功 2/2」
iw dev                                  # 查看实际无线接口名
```

用系统网络管理器连接 Wi-Fi。重启后默认需要手动执行 `sudo modprobe zt9612`，再接入设备。
其他安装方式、DKMS 和卸载见[安装指南](INSTALL.md)。

> [!WARNING]
> 请勿反复卸载和加载模块，实测曾导致整机失联。换模块请重启。若持续出现 `-110` 或
> `hello ack timeout`，请先保存日志，再按[冷启动恢复步骤](TROUBLESHOOTING.md#recovery)处理。

## 在 Windows 上开发

将 [KmodLab](https://github.com/Spkicn/KmodLab) 与本仓库放在同一父目录。
装好 WSL2 和 Ubuntu 26.04 后，在本仓库根目录打开 PowerShell，或在 VS Code 按 `Ctrl+Shift+B`。

```powershell
..\KmodLab\kmodlab.cmd doctor
..\KmodLab\kmodlab.cmd test kmodlab.toml
```

[项目配置](kmodlab.toml)复用 [driver/Makefile](driver/Makefile)，在 Linux 中编译 `zt9612.ko`，
核对 USB 别名，并在 QEMU 中检查加载和驱动注册。无需接入网卡或提供固件。
运行 `python ci/test_devtest.py` 可用合成帧检查 IPC 自检脚本。使用 KmodLab 0.14 时，
还可[校验本地固件、只读检查 USB 状态并预生成无线测试镜像](CONTRIBUTING.md#本地固件和-usb-检查)。

## 已知问题与路线图

| 项目 | 当前情况与下一步 |
|---|---|
| 固件装载超时 | 开发版增加[分块错误定位](TROUBLESHOOTING.md#issue1)和默认关闭的 `fw_guard` 检查。透传超时原因待实机确认 |
| 开机自动加载 | 完整启动流程待复验，安装脚本默认禁止自动加载 |
| 聚合 | 固件站点会话与 A-MPDU 均已实测，未提高吞吐。UDP 满载可能触发固件断言，请保持 `ampdu_en=0` |
| 设备兼容性 | 需要更多内核和主板的实机结果，以及支持 A-MSDU 的接入点和 802.1X 环境 |
| 驱动维护 | IPC、聚合和拔卡修复仍在独立分支，需要分别验证初始化、联网和拔卡 |

## 实现与贡献

[驱动源码](driver/zt9612.c)依次实现固件装载、同步 IPC 和 mac80211 接口。
控制消息走 EP8-OUT，接收走 EP4-IN，数据发送走 EP5-OUT。每条 IPC 请求都要等待对应确认，
驱动每 5 秒发送心跳以维持固件运行。更多细节见[模块参数与设备接口](PARAMETERS.md)及[参数模板](zt9612.conf)。

- **反馈问题**请先[采集并脱敏日志](TROUBLESHOOTING.md)，再提交 [Issue](https://github.com/Spkicn/zt9612-linux/issues)。安全问题请按[安全策略](SECURITY.md)私下报告。
- **参与开发**请阅读[贡献指南](CONTRIBUTING.md)。版本历史和实验更正见[变更记录](CHANGELOG.md)。

## 来源与许可

本项目基于设备可观测的 USB 行为和公开的 RivieraWaves rwnx 消息框架独立实现，
参考了 AIC8800 系驱动的分层思路，以及 morrownr、lwfinger 系驱动的构建与文档组织方式。
项目与芯片厂商无隶属关系，采用 [GPL-2.0-only](LICENSE) 许可。
仓库不分发厂商固件、Windows 驱动或反编译产物。源码注释中的 `docs/` 与 `re/` 指向本地研究资料。
