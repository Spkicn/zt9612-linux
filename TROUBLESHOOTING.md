# 故障排查与恢复

**简体中文** · [English](TROUBLESHOOTING.en.md)

先在 Linux 目标机上保存现场。若是 KmodLab 编译或虚拟机启动失败，请先看
[开发指南](CONTRIBUTING.md#kmodlab)和该次运行的 `build.log`、`serial.log`。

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

[Issue #1](https://github.com/Spkicn/zt9612-linux/issues/1) 中的两种现象可以同时出现。
先保存首次异常前后的原始日志。下面的命令只读本次启动的内核日志，不重装驱动。

```bash
sudo dmesg --time-format=raw | python3 scripts/zt9612-events.py
```

### 从首次异常判断下一步

在一次启动内按端口分别阅读摘要。先找到首次异常，再查看后续是否出现同一端口的 USB 断开和枚举。

| 事件顺序 | 如何处理 |
|---|---|
| 固件握手收到应答，随后写入或启动失败 | 记录失败步骤、块号和错误码。此时还没进入联网阶段 |
| 已关联，扫描开始，切频未收到确认或扫描中止 | 保留前后关联状态和信标计数。若 USB 设备仍在，记录工作信道是否收到确认 |
| 已联网，TX 报错，USB 断开，随后同一端口重新枚举 | 报告首次 TX 错误和完整枚举顺序。即使此前有工作信道确认，也要单独记录 USB 故障 |

“已关联”和“未关联”是驱动每次报告配置变化时的状态，可能重复。孤立的“未关联”不能证明刚发生掉线。
启动时从光盘模式切换到网卡模式也可能出现 USB 断开。日志不完整时请注明缺失的时间段。

### 在虚拟机外保存摘要

若虚拟机可能卡住，请在插卡前从宿主机启动采集。下面的示例使用已配置的 SSH 别名
`ubuntu24`，要求该账号有权读取系统日志。可先在客户机终端运行 `journalctl -k -n 1` 确认。
将 `--save` 后的文件名换成未使用的路径。PowerShell 7 中可执行以下命令。

```powershell
ssh ubuntu24 "journalctl -k -t kernel -n 0 -f -o short-monotonic --no-hostname --no-pager" | python -X utf8 scripts/zt9612-events.py --save usb-events.txt
```

宿主机只保存已识别的摘要，逐条刷新并同步到磁盘。SSH 中断前尚未送达的事件仍会丢失。
如果客户机需要 sudo，请使用已授权的日志读取方式，不要在命令行中写入密码。
原始日志含设备标识，仍应单独留在本地。

脚本按出现次序给物理端口编号，只输出启动秒数和已知事件字段。日志已滚动时可能缺少事件。
请保留本地原文，反馈时提供经检查的摘要、内核版本、源码版本和本地改动。

### 固件装载失败

如果 `hello ack: yes` 后出现
`bulk OUT failed (-110)` 和 `firmware boot failed: -110`，故障发生在固件装载阶段。
握手应答不能证明装载完成。停止重试，保存日志，确认设备断电后再测试。
使用 VMware 时，先检查客户机的 `lsusb` 和 `dmesg` 是否确实出现 `350b:9612`。
宿主机提示连接、客户机只出现 `VMware Virtual USB Hub` 时，仍不能确认网卡已交给 Linux。
若交接弹窗期间 SSH 中断，请保留宿主机的 `vmware.log`，恢复后核对客户机本地日志和两种模式的枚举顺序。
此时尚未进入联网阶段，调整扫描恢复开关无法处理本次失败。

开发版默认记录失败的写入步骤与长度（`fw out`）、分段内的块号（`fw block`，从 1 开始）
或分段确认错误（`fw ack`）。例如，`主固件 写入失败 第73/449块 -110` 表示主固件第 73 块
写入超时。USB 实传长度只代表主机返回值，无法据此判断设备是否已处理该块。

在已验证的 ROM 上，可单独测试 `fw_guard=1`。先断电拔卡，在独立启动的测试机上加载开发版
`sudo modprobe --ignore-install zt9612 fw_guard=1`，确认 `/sys/module/zt9612/parameters/fw_guard`
为 `Y` 后再接卡。保留默认组做对照，其他参数不变。遇到错误请留存日志并停止，恢复默认值时先拔卡，
重启后不带该参数加载。禁止在运行中反复卸载和重载模块。

| 开启检查后的摘要 | 含义 |
|---|---|
| 固件握手应答异常、分段确认失败 `-71` | 驱动也会在应答格式、长度或地址不匹配时返回 `-EPROTO`。其他 ROM 版本可能使用不同格式 |
| 分段确认失败 `-5` | 分段确认中状态字段非零 |
| 固件写入失败 `-121` | 检查 `sent`，USB 调用成功但实传长度不足时驱动会主动停止 |
| 等待固件启动通知超时 | 运行命令发出后，未在时限内收到匹配的启动通知，尚未进入 IPC 初始化 |

### 联网后 USB 重新枚举

如果已连接后出现 `-110`（超时）或 `-71`（协议错误）并重新枚举，请先停止测试。
开发版单帧报错中的 `sent` 是 USB 实传与请求字节数，`scan` 表示是否正在扫描。
`hb_age_ms` 是距最近一次主机成功发送心跳的毫秒数，首次成功前从启动接收时算起。
这些字段不能证明固件收到心跳，也不能单独确定断开原因。

若同时有 `no settings firmware, skipping`，先[补齐配置块](firmware/README.md#只有主固件时如何准备配置块)。
在可断电恢复的测试机上，用相同内核、干净源码、默认参数和同一接入点复测，暂不启用扫描恢复。
记录首次异常前后各约 30 秒的事件。原帖已报告恢复信道后仍有 USB 故障。

### USB 设备仍在，扫描后收不到信标

开发版可在独立测试机对照 `scan_restore=0`
和 `scan_restore=1`。保持两份固件、内核、接入点和其他参数不变。分别冷启动，禁止热卸载。
在插卡前执行对应的加载命令，下面仅展示实验组。

```bash
sudo modprobe --ignore-install zt9612 scan_restore=1
cat /sys/module/zt9612/parameters/scan_restore
```

回读应为 `Y`，默认组为 `N`。在同一接入点保持关联至少 120 秒并覆盖三次后台扫描。
对比扫描前后 `iw dev 接口名 station dump` 的 `beacon rx`、`rx packets` 增量和
[绑定接口的大包测试](#ping)。恢复确认只说明收到命令应答，仍需确认收包恢复和关联保持。
若开启恢复且扫描开始时已记录工作信道，解除关联会取消尚未发出的回切。
即使此时已经解除关联，切频或收尾命令失败仍会中止本次扫描。请保留首次失败前后的日志。
该开关无法消除扫描期间离开工作信道造成的丢包。若超时、掉线或出现内核告警，立即保存日志，
停止测试，按[恢复步骤](#recovery)断电后回到默认配置。

<a id="ipc"></a>

## IPC 自测中途停止

在扫描、关联和打流之前运行 `sudo python3 scripts/zt9612-devtest.py --execute --seconds 20`。
请勿同时运行其他读写 `/dev/zt9612` 的程序。该节点共用接收队列，扫描也会读取确认。

- 「请求前已有旧确认」或「接收队列持续繁忙」表示脚本在本次写入前停止。先排查并发访问。
- 超时、断连、应答长度异常或取 MAC 返回非零状态时，脚本停止发送。请保存报错和内核日志，
  检查初始化及固件状态，避免循环重试。提交日志前请隐去内核打印的 MAC 等标识。
- 「往返成功 2/2」只表示基础检查通过。指定 `--seconds 20` 时还要看最后的「稳定性：4/4」
  和退出码 0。稳定性检查只验证固件持续响应，联网仍需单独验证。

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

## 提交问题

请先删除日志中的 MAC、SSID、接口名、主机名、IP 和凭据，再按[问题模板](.github/ISSUE_TEMPLATE/bug_report.md)
提交到 [Issues](https://github.com/Spkicn/zt9612-linux/issues)。附上内核版本、安装方式、
复现步骤和相关日志。不要上传固件、密钥或原始抓包。安全问题请[私下报告](SECURITY.md)。
