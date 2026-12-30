---
name: Bug report / 问题报告
about: 加载失败、dmesg 报错、设备异常等
title: ''
labels: bug
assignees: ''
---

<!--
中文/英文都可以。请尽量把下面的信息填全 —— 无线网卡驱动的问题几乎都能从
dmesg 与 lsusb 里看出来；信息缺失时只能来回问，效率很低。
-->

可用 `sudo ./scripts/collect-debug-info.sh` 采集实机信息。请先隐去 MAC、SSID、接口名、
主机名、IP 和凭据。若仅在 KmodLab 中复现，请填写目标内核、命令、失败阶段和日志摘要，
跳过实机专用项。安全问题请按 SECURITY.md 私下报告。

## 1. 硬件与系统

- 网卡型号 / 外壳丝印：
- `lsusb | grep -i 350b` 的输出：
- 内核版本和架构（`uname -rm`）：
- 驱动版本、源码提交号和本地改动：
- 发行版与版本：
- Secure Boot 状态（`mokutil --sb-state`）：

## 2. 安装方式

- [ ] `install-driver.sh`
- [ ] `install-driver.sh --dkms`
- [ ] 手动 `make` + `make install`
- [ ] 其他（说明）

固件是否已安装？请贴上校验结果：

```bash
sha256sum /lib/firmware/zt9612_fw.bin /lib/firmware/zt9612_settings.bin
# 期望 8562003c...  (219076 B)  /  58c2d73a...  (212 B)
```

## 3. 驱动状态

```bash
modinfo zt9612 | head -20
lsmod | grep zt9612
ls -l /dev/zt9612
cat /proc/sys/kernel/tainted      # 外部模块加载后非 0 是正常的
```

## 4. 首次异常前后的脱敏记录

掉线或反复重连时，先从仓库根目录运行下面的只读命令。请核对摘要后粘贴，原始日志留在本地。
若脚本不可用，请手动摘录首次异常前后各约 30 秒的脱敏事件。

```bash
sudo dmesg --time-format=raw | python3 scripts/zt9612-events.py
```

```
（把脱敏摘要贴在这里）
```

## 5. 现象描述

- 首次异常发生在固件装载、扫描还是联网传输期间：
- 同一端口是否出现 USB 断开和重新枚举，先后顺序如何：
- 若测试扫描恢复，填写 `scan_restore` 回读值、扫描次数、信标和收包变化：

- 期望发生什么：
- 实际发生什么：
- 是否可复现（每次 / 偶尔 / 只出现一次）：
- 设备最终处于哪个状态：`f179`（光驱）/ `9612`（网卡）/ 完全消失

## 6. 已经尝试过

- [ ] 物理拔插网卡（拔下等 10 秒）
- [ ] 重启机器
- [ ] 重新切模式（`sudo ./scripts/switch-to-wifi-mode.sh`）
- [ ] 换了另一个 USB 口 / 换了根线
- [ ] 关闭 Secure Boot 或完成 MOK 注册

## 7. 其他

- 这个网卡在 Windows 上是否正常工作：
- 之前是否有某个版本/某次改动后开始出问题：
- 补充说明：
