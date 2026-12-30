# 故障排查与恢复

**简体中文** · [English](TROUBLESHOOTING.en.md)

在 Linux 目标机的仓库根目录执行以下命令，先保存日志再排障。

```bash
sudo ./scripts/collect-debug-info.sh
```

脚本只读系统状态，在当前目录生成 `zt9612-debug-<时间戳>.txt`，含最近 200 行内核日志。
安装脚本会清空内核日志，排查时请勿先重装。

## 按现象定位

| 现象或报告内容 | 下一步 |
|---|---|
| USB 设备段没有 `350b:` | 用 `lsusb` 检查连接、USB 口和设备型号 |
| 只有 `350b:f179` | 当前为光盘模式。按[安装指南](INSTALL.md)准备固件和切换规则，先确认模块已加载 |
| 固件校验报 `No such file` 或哈希不符 | 对照[固件清单](firmware/README.md)检查两个文件，重新运行 `scripts/install-firmware.sh` |
| `Key was rejected by service` | 检查 `mokutil --sb-state` 和 `modinfo -F signer zt9612`，按[签名说明](INSTALL.md#secure-boot)处理 |
| `modprobe` 返回成功，但 `lsmod` 没有 `zt9612` | 检查是否有 `install zt9612 /bin/true` 守卫。开发机确认要加载时用 `sudo modprobe --ignore-install zt9612` |
| 重编后仍加载旧代码 | 用 `modinfo -n zt9612`、`dkms status` 核对 `extra/` 与 `updates/dkms/`。只保留一种安装方式，重启切换模块 |
| 持续出现 `hello ack timeout`、`can't set config #1`、`-110` 或 `Entity not found` | 检查是否错过固件装载窗口。多次超时后停止尝试，按[冷启动步骤](#recovery)恢复 |
| 日志中出现 `assert`、`macif.c` 或 `scm_admin` | 保存完整日志和参数，断电恢复后用默认参数复测。尤其检查聚合和站点会话是否关闭 |
| 已有 `M1+M2 done`，但无法联网 | 检查 `/dev/zt9612` 和 IPC 自测，再用 `iw dev` 和 `ethtool -i 接口名` 确认接口，检查关联、密钥和 DHCP |
| `WARNING:`、`BUG:`、`Oops`、`Call Trace` | 保存异常前后至少 20 行日志和复现步骤，停止重复装卸 |
| 内核日志为空或权限不足 | 用 `sudo` 重新采集，检查 `sudo dmesg` 是否可读 |

<a id="issue1"></a>

## 后台扫描后掉线或 USB 循环重连

[Issue #1](https://github.com/Spkicn/zt9612-linux/issues/1) 同时收到了扫描后失去关联和 USB 反复重枚举的反馈。
下面的命令从本次启动的日志中筛选关键行。请用新的文件名，避免覆盖之前的记录。

```bash
sudo dmesg --time-format=raw > zt9612-kernel.log
grep -E 'zt9612|USB disconnect|idVendor=350b' zt9612-kernel.log
```

按**同一端口**查找首次异常及其前后各约 30 秒的事件。日志可能已滚动。原始文件只留在本机，提交前先脱敏。

| 首次异常前后的顺序 | 如何判断 |
|---|---|
| `hello ack: yes` 后出现 `bulk OUT failed (-110)` 和 `firmware boot failed: -110` | ROM 已应答，但固件启动失败。保存日志后断电恢复。虚拟机还需确认客户机确实看到 `350b:9612` |
| `assoc=1`，扫描后出现 `assoc=0`，USB 仍在 | 记录 `scan: 开始`、`scan: 结束`、切频是否缺确认，以及 `iw dev 接口名 station dump` 中信标和收包变化。单条关联状态不足以认定掉线 |
| `tx: bulk OUT 失败` 后出现 `USB disconnect` 和重新枚举 | 停止测试，保留首次错误码（如 `-110` 或 `-71`）和 USB ID 出现顺序。开机时光盘模式切到网卡模式也可能发生断开 |

若出现 `no settings firmware, skipping`，请核对[两份固件](firmware/README.md)。
USB 循环断连原因仍待查。工作信道收到确认也不能证明收包已经恢复。

**仅限测试分支**。main 没有 `scan_restore` 参数和事件摘要工具。需要对照时请使用[测试分支的代码和说明](https://github.com/Spkicn/zt9612-linux/blob/49f2a1a05532d49bcd923e1b06c6af4b127d2cc0/TROUBLESHOOTING.md#issue1)。
在独立测试机上保持内核、固件和接入点一致，分别冷启动测试关闭和开启恢复的情况。稳定时至少观察 120 秒，覆盖三次扫描并进行[绑定接口的测试](#ping)。首次超时、掉线或出现内核告警即停止。

<a id="ipc"></a>

## IPC 自测

主分支脚本会立即读写 `/dev/zt9612`。请在扫描、关联前的空闲状态运行，避免其他程序同时读取该节点。

```bash
sudo python3 scripts/zt9612-devtest.py --seconds 20
```

基础检查应显示「往返成功 2/2」，延长测试还应显示「稳定性：4/4」。退出码只反映基础检查，需另看延长测试的计数。
若超时请保存错误与内核日志，避免循环重试。分享前隐去 MAC 和应答载荷。联网仍需单独验证。

<a id="recovery"></a>

## 设备挂死后如何恢复

切到网卡模式后，芯片 ROM 只在短时间内接受固件。重复下载或固件断言可能让设备失去响应。
如果正常运行后又变回光盘模式，还应检查每 5 秒一次的固件心跳是否中断。

> [!WARNING]
> 不要反复执行 `rmmod` 和 `insmod`，这曾导致整机失联。换模块请重启。
> 若设备已经挂死，热重启、USB 逻辑复位和重新绑定驱动在测试机上均未能恢复。

测试机验证过的远程恢复方式是 **S5 关机使 USB 供电断开，再由 RTC 唤醒**。
不同主板的待机供电和唤醒支持各异。以下命令会关闭整台机器，请先保存工作，
确认主板支持从 S5 唤醒并具备备用开机手段。成功设置闹钟后才会关机。

```bash
sudo rtcwake -m no -s 180 && sudo systemctl poweroff
```

唤醒后按[安装指南](INSTALL.md)检查加载状态。默认黑名单仍会阻止模块自动加载。
若主板在 S5 仍给 USB 供电，可在现场拔下网卡，待模块准备好后重新插入。

<a id="ping"></a>

## 已连接但速度慢或不稳定

先用 `iw dev` 和 `ethtool -i 接口名` 确认无线接口。将下方 `IFACE` 替换为实际名称。
若没有该接口的默认网关，请先检查 DHCP 和路由。多网卡同网段时尤其要核对出口。

```bash
IFACE=实际无线接口名
iw dev "$IFACE" link
ip -4 -br addr show dev "$IFACE"
GW=$(ip -4 route show default dev "$IFACE" | awk '/via/ {print $3; exit}')
if [ -n "$GW" ]; then
    ip route get "$GW" oif "$IFACE"
    ping -I "$IFACE" -c 20 "$GW"
    ping -I "$IFACE" -M do -s 1472 -c 5 "$GW"
fi
ip route get 223.5.5.5 oif "$IFACE"
ping -I "$IFACE" -c 20 223.5.5.5
```

- 比较网关和公网的丢包率、平均延迟和波动。只有公网异常时，检查上游网络和对端是否允许 ICMP。
  1472 字节载荷测试以 IPv4、MTU 1500 为前提。运行时修改 MTU 可能短暂断开关联。
- `iw link` 的发送速率和 USB 传输耗时不能代表实际吞吐。参考[端到端实测](README.md#实测性能)，
  厂商近端接收程序读到的 95.3 Mbit/s 与该测试口径不同。
- 日常使用建议保留 `ampdu_en=0`。启用聚合后，UDP 持续满载可能触发固件断言和 USB 重新枚举。
  r44 的对照实验中启用拥塞预测后未复现，测试条件和风险见[模块参数](PARAMETERS.md)。

建议同时记录网关和公网的丢包率、平均延迟与 `mdev` 抖动，并注明内核、频段、信道、距离和环境。
若固件断言，请在恢复供电后先确认 `ampdu_en=0`、`sta_add_en=0`、`key_en=2` 和 `agg_pred_us=0`。

## 提交问题

请先删除日志中的 MAC、SSID、接口名、主机名、IP 和凭据，再按[问题模板](.github/ISSUE_TEMPLATE/bug_report.md)
提交到 [Issues](https://github.com/Spkicn/zt9612-linux/issues)。附上内核版本、安装方式、
复现步骤和相关日志。不要上传固件、密钥或原始抓包。安全问题请[私下报告](SECURITY.md)。
