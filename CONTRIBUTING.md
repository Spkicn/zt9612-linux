# 贡献指南

**简体中文** · [English](CONTRIBUTING.en.md)

## 1. 可以参与的工作

后续开发以社区贡献为主。即使没有补丁，也可以在 [Issue #1](https://github.com/Spkicn/zt9612-linux/issues/1)
补充一次有明确测试条件的成功或失败记录。遇到设备失联，请先停测并保存日志。

| 你有的条件 | 最有帮助的结果 |
|---|---|
| 有掉线日志 | 按[排查指南](TROUBLESHOOTING.md#issue1)提取同一端口的时间线，附首次异常前后各约 30 秒的脱敏摘要 |
| 有独立测试机和网卡 | 同一内核和接入点，分别记录扫描恢复关闭和开启时的关联、信标增量、丢包和 USB 事件。出现异常立即停止 |
| 只有源码 | 在装有 GCC 的环境运行 `python3 ci/test_scan_probe_mode.py` 和 `python3 ci/test_issue1.py -v`，为缺失的边界条件补回归用例 |

补丁请一次处理一个问题。写清修改前如何复现、修改后如何验证，以及哪些结果仍需实机确认。

- **测试兼容性**。报告内核版本、主板、加载和联网结果。失败时请附[脱敏后的日志](TROUBLESHOOTING.md)。
- **验证无线功能**。有支持 A-MSDU 的接入点或 802.1X 测试环境时，请在 Issue 中说明测试条件。
- **完善开发流程**。欢迎补充 KmodLab 回归用例、安装脚本测试和文档修正。
- **补充公开资料**。欢迎提供厂商公开文档的链接，特别是固件选速和接收速率字段的说明。请勿上传厂商文件。

当前状态见 [README](README.md#项目状态)。涉及实机的改动先读[硬件相关纪律](#5-硬件相关纪律)，
所有提交都需遵守[公开边界](#6-不要提交的内容)和 [DCO](#41-dco)。

## 2. 开发环境

<a id="kmodlab"></a>

### 在 Windows 上用 KmodLab 开发

本节使用 [KmodLab 0.14.0 beta](https://github.com/Spkicn/KmodLab) 和 WSL2 中的 Ubuntu 26.04（x86_64）。
首次准备 SDK 需要网络和至少 1.5 GiB 可用空间。Kbuild 会在 WSL 中执行项目构建命令，请使用可信源码和普通用户。

在 `zt9612-linux` 根目录打开 PowerShell，已有同级 `KmodLab` 目录时跳过克隆。

```powershell
git clone https://github.com/Spkicn/KmodLab.git ..\KmodLab
wsl -l -v
# 默认发行版名为 Ubuntu，若实际名称不同，按列表设置
# $env:KMODLAB_DISTRO = "Ubuntu-26.04"
..\KmodLab\kmodlab.cmd doctor
..\KmodLab\kmodlab.cmd test kmodlab.toml
```

在 VS Code 打开驱动仓库，按 `Ctrl+Shift+B` 执行同一测试，也可从「运行任务」选择仅编译。
[编辑器任务](.vscode/tasks.json)使用同级目录。若框架在其他位置，直接从驱动根目录调用其启动器即可。
原生 Ubuntu 26.04 下可从框架目录运行 `python3 -m kmodlab test ../zt9612-linux/kmodlab.toml`。

[配置文件](kmodlab.toml)指定 `driver/` 为源码目录，KmodLab 会复制该目录到临时工作区，
请勿把私钥或固件留在其中。测试使用现有的 `obj-m += zt9612.o`，不运行安装脚本。

| 阶段 | 通过条件 |
|---|---|
| `build` | 生成 `zt9612.ko`，`modinfo` 中 USB 别名以 `usb:v350Bp9612d` 开头 |
| `test` | 编译后在 QEMU 加载模块及依赖，出现 `KML_LOADED zt9612` 和 `KML_EXISTS /sys/bus/usb/drivers/zt9612`。关机后最终输出 `PASS test zt9612` 和内核版本，退出码为 0 |
| 实机 | Linux 目标机重新编译、按需签名，用真卡验证固件、IPC、扫描、关联和联网，步骤见[安装与验收](INSTALL.md) |

无卡测试不会调用设备的 `probe`，也不会创建 `/dev/zt9612` 或无线接口。
查看命令末尾打印的 `report.html`。报告在框架的 `runs/` 下，`build.log` 记录编译过程，`serial.log` 记录客户机日志。
反馈时注明测试层次并隐去本地路径和设备标识。

### 本地固件和 USB 检查

[固件测试配置](kmodlab-firmware.toml)需要 KmodLab 0.10 或以上。请先用 `--version` 确认版本。
0.9 用户继续使用上面的 `kmodlab.toml`。把下面的示例路径换成存放[两份固件](firmware/README.md)的目录，
文件名必须是 `zt9612_fw.bin` 和 `zt9612_settings.bin`。固件不入库。

```powershell
..\KmodLab\kmodlab.cmd --version
..\KmodLab\kmodlab.cmd test kmodlab-firmware.toml --firmware-dir "D:\local\firmware"
..\KmodLab\kmodlab.cmd usb
# 把下面的总线号换成上一条命令列出的 Windows 总线号
..\KmodLab\kmodlab.cmd usb --check 350b:9612 --windows-bus 1-3 --json
```

第一条测试仍是无卡测试。主机和客户机分别校验 SHA-256，串口日志应出现两条 `KML_FIRMWARE_OK`。
这只能确认客户机里的文件符合预期。未指定 `--firmware-dir` 时无卡测试跳过固件。

两条 `usb` 命令只读取本机状态，不共享或接管设备。未共享时预检返回非零退出码，
`ready` 为 `false`。检查 `issues` 和 `warnings`，不要强制替换 Windows 驱动。
真卡测试另需确认独立网络和断电恢复条件。使用固件配置透传时必须提供 `--firmware-dir`
和 `--require-bound`。框架还会等待 `/dev/zt9612`，节点出现后仍需单独验证 IPC 往返和无线功能。

### 只准备无线测试镜像

使用 KmodLab 0.14 和框架自带的 WPA2 示例配置。把固件目录换成本机路径，
保留 `--prepare-only`。内核和依赖已缓存时可加 `--offline`。

```powershell
..\KmodLab\kmodlab.cmd test kmodlab-firmware.toml --prepare-only --firmware-dir "D:\local\firmware" --wifi-profile ..\KmodLab\examples\wifi\station.toml --usb 350b:9612 --require-bound --bidirectional
```

`PASS prepare` 表示主机已校验固件、编译驱动并准备镜像。此步骤不启动客户机、不接管网卡、
不询问密码，也没有实际收发数据。实机测试前请阅读[框架的无线测试说明](https://github.com/Spkicn/KmodLab/blob/main/docs/station.md)，
只在本地 `station.local.toml` 中保存测试网络参数，不要写入密码。Windows 已初始化过的网卡
再次装载固件前需要断电复位，并确保驱动能在 ROM 接收窗口内接管设备。

### 选择内核

```powershell
..\KmodLab\kmodlab.cmd build kmodlab.toml
..\KmodLab\kmodlab.cmd kernels --available
# 用本机已缓存且支持无线栈的内核替换示例版本
..\KmodLab\kmodlab.cmd test kmodlab.toml --offline -k 7.0.0-34-generic -k 7.0.0-48-generic
```

KmodLab 的基础调试内核默认没有无线栈。若 `modpost` 报 `ieee80211_* undefined`，
改用 Ubuntu 通用内核，或用[无线配置片段](ci/kmodlab-wifi.config)单独构建调试内核。
构建需要额外数 GiB 空间，不改变默认内核。将第二条命令的版本替换为第一条打印的 `Kernel ready` 值。

```powershell
..\KmodLab\kmodlab.cmd kernel-build --name zt9612 --config ci/kmodlab-wifi.config -j 4
..\KmodLab\kmodlab.cmd test kmodlab.toml -k 7.0.14-kml-zt9612 --offline --kmemleak
```

该配置在框架的调试内核上启用无线栈、cfg80211 和 mac80211。
`KML_KMEMLEAK_CLEAN` 仅表示本次扫描未发现疑似泄漏，无法验证拔卡、收发和固件异常路径。

### 离线验证固件装载、IPC 和排查工具

在仓库根目录运行以下命令。Python 脚本只用标准库，第一项还需支持 C11 的 GCC。
测试使用合成固件、帧和日志，无需真卡、厂商文件或内核头文件。

```bash
python ci/test_fw_guard.py
python ci/test_devtest.py -v
python ci/test_issue1.py -v
```

第一项提取驱动的 M1 函数，在模拟 USB 环境逐次注入短写与超时，并检查异常应答后的停止位置。
后两项检查 IPC 应答顺序、长度、超时处理、配置块生成以及事件摘要脱敏。
KmodLab 可给 `test kmodlab.toml` 添加 `--param fw_guard=Y` 或 `--param fw_guard=N` 检查模块参数。
无卡加载无法验证固件装载和无线收发。真卡验收见[启动排查](TROUBLESHOOTING.md#issue1)和
[IPC 自测](TROUBLESHOOTING.md#ipc)。

### 在 Linux 目标机上开发

准备匹配当前内核的头文件和[编译依赖](INSTALL.md)。在仓库根目录运行 `make -C driver`。
驱动行为变更请附实机日志，涉及数据面时还要验证 DHCP 和绑定无线接口的大包 ping。
没有真卡时，请明确标记「未实机验证」。公开 CI 的编译矩阵与本地 KmodLab 测试各自独立。

## 3. 代码规范

面向用户的指南保留中文原文，英文版使用同目录的 `*.en.md`。更新命令、默认值和验证范围时请同步两版。
历史实验记录保留中文，英文变更记录概述发布内容和当前未发布改动。

### 3.1 风格

- 遵循内核代码风格（`Documentation/process/coding-style.rst`）：制表符缩进，宽度 8；
  括号与空行遵循 K&R；函数名小写加下划线
- 行宽方面，内核文档建议单行不超过 80 列，checkpatch 的默认上限是 100 列。本仓库沿用 100
  （见 `.checkpatch.conf`），新代码尽量控制在 80 到 100 之间，并且不要为了折行而拆断
  用户可见的字符串
- 提交前运行：

  ```bash
  cd driver && make checkpatch
  ```

- CI 也会运行 checkpatch（`.github/workflows/checkpatch.yml`）。存量告警不阻塞合并，
  但新增代码不应引入新的告警
- `.editorconfig` 已配置好缩进、换行与编码，请让编辑器读取它

### 3.2 SPDX 头

每个文件都需要许可证标识：

```c
// SPDX-License-Identifier: GPL-2.0-only
```

本仓库统一使用 GPL-2.0-only，因为驱动直接调用了 `ieee80211_*` 等 GPL-only 符号。
新文件请照抄，不要引入其它许可证。头文件用 `/* */` 形式，脚本放在 shebang 之后。

### 3.3 内核侧约定

- 日志统一使用 `dev_info`、`dev_warn`、`dev_err(&z->intf->dev, ...)`，关键阶段打点，
  便于与 `dmesg` 时间线对照，不要直接用 `printk`
- 时间判断使用 `jiffies` 与 `msecs_to_jiffies()`，不要忙等
- 发起 USB 传输前检查 `z->alive`。卸载或拔出后不得再发起 USB 传输，这是对已知挂机问题的
  加固措施，详见 [TROUBLESHOOTING.md](TROUBLESHOOTING.md)
- 收尾路径禁止无界等待。`usb_kill_urb()` 在设备挂死时会永久阻塞，本驱动改用
  `usb_poison_urb()` 加 2 秒上限，超时后故意泄漏实例，而不是造成 use-after-free。
  新增收尾代码请沿用这一模式
- 不要调用 `usb_set_interface()`。本设备只有单个 alt setting，实测调用后行为异常
- IPC 必须一问一答：发送一条，等到对应 CFM，再发下一条。连续发送会让固件断言崩溃
- 心跳不能中断：初始化开始后每 5 秒发送一次 `0x05c2`，否则固件看门狗复位

### 3.4 文件组织

[driver/zt9612.c](driver/zt9612.c) 是唯一参与编译的源文件。`driver/zt9612_fw.c` 只保留作对照。

| 路径 | 从哪里开始读 |
|---|---|
| 固件 | `zt_boot()` 解析 `ZT` 容器，分块传输，按整段计算 XOR16，等待启动通知 |
| 控制 | `zt_cmd()`、`zt_send()`、`zt_recv()` 与 `zt_run_init()`。`WLAN` 帧头后接小端长度、类型和载荷，IPC 使用 `lmac_msg`，主机 `src_id=100` |
| 数据 | 发送工作项 `zt_tx_work()` 构造描述符并提交 USB 传输，接收端由 `zt_rx_inject()` 向 mac80211 递交帧 |
| 拔卡 | `zt_disconnect()` 先禁止新 I/O，再按有界等待规则停止收发 |

## 4. 提交规范

### 4.1 DCO

每个提交都需要 `Signed-off-by` 行，表示同意下面的
[Developer Certificate of Origin 1.1](https://developercertificate.org/)：

```
Developer's Certificate of Origin 1.1

By making a contribution to this project, I certify that:

(a) The contribution was created in whole or in part by me and I have the right
    to submit it under the open source license indicated in the file; or

(b) The contribution is based upon previous work that, to the best of my
    knowledge, is covered under an appropriate open source license and I have
    the right under that license to submit that work with modifications,
    whether created in whole or in part by me, under the same open source
    license (unless I am permitted to submit under a different license), as
    indicated in the file; or

(c) The contribution was provided directly to me by some other person who
    certified (a), (b) or (c) and I have not modified it.

(d) I understand and agree that this project and the contribution are public
    and that a record of the contribution (including all personal information
    I submit with it, including my sign-off) is maintained indefinitely and may
    be redistributed consistent with this project or the open source license(s)
    involved.
```

`git commit -s` 会自动添加该行。

### 4.2 提交信息

```
<区域>: <一句话说明做了什么>

为什么这么做（背景、现象、根因）。

验证方式与结果（命令与关键输出）。没有实机验证的改动要写明。
Signed-off-by: 你的名字 <you@example.com>
```

- 区域使用 `driver`、`scripts`、`docs`、`ci`、`build`
- 标题使用祈使句，不超过 75 字符，需要同时说明改了什么以及为什么需要
- 正文按 75 列折行；一个提交只做一件事，保持可 bisect

### 4.3 分支与 PR

- 从 `main` 拉分支，命名如 `fix/xxx`、`feat/m3.2-scan`
- PR 描述中写清改了什么、为什么改、如何验证，CI 必须通过
- 涉及驱动行为变更的 PR 必须附 dmesg 证据；没有硬件条件的改动请明确标注「未实机验证」

## 5. 硬件相关纪律

以下几条不是风格问题，而是会把机器搞挂的问题（项目内部另有一份完整的开发规范
`docs/12-后续开发规范.md`，含任务分级、证据门槛与"已证伪方向"清单；它保留在开发者本地，
公开仓库不含该目录）：

1. 不要在运行中的机器上反复 `rmmod` 与 `insmod`。这已经两次把整机变成「能 ping、能连 22
   端口，但 sshd 发不出 banner」的状态，只能硬重启。需要换模块时请重启机器。
2. 开发期不要让模块开机自动加载。模块放入 `/lib/modules/$(uname -r)/extra/` 后，USB
   modalias 会在开机时自动加载它；如果新模块有问题，机器会直接失联。做法是保留
   `blacklist zt9612`，它只阻止自动加载，手动 `modprobe` 仍然可用。
3. 每次实验前执行 `sudo dmesg -C`，结束后执行
   `sudo dmesg > ~/dmesg_$(date +%H%M%S).txt`。整机失联时 `/var/log` 中的内容不保证能留下。
4. 改动顺序是先用户态验证，再进内核。协议类改动请先用 Python 或用户态原型跑通，再搬进
   驱动，避免反复把芯片搞挂。
5. 重新灌固件前必须断电复位（切换一次模式，或**冷启动**——见第 6 条）。同一上电周期内
   重复装载会失败。
6. 芯片挂死后（`-110`、`Entity not found`、`hello ack timeout`）用**冷启动复位**：
   `sudo rtcwake -m no -s 180` + `sudo systemctl poweroff`，等 RTC 唤醒（r42c 定案，
   可远端自动完成，**不需要物理拔插**）。只有**真正断 USB VBUS** 才会重开芯片 ROM
   的秒级固件接收窗口；热 `reboot`、端口 disable、设备/驱动 unbind-bind、
   `USBDEVFS_RESET`、`authorized` 往返、`xhci_hcd` unbind→bind 全部实测无效。
   操作前请先看[恢复要求](TROUBLESHOOTING.md#recovery)。

## 6. 不要提交的内容

`.gitignore` 已经挡住大部分，但仍请自查：

| 不要提交 | 原因 |
|---|---|
| `*.bin`、`*.sys`、`*.inf`、`*.cab`、`*.exe` | 厂商固件与 Windows 驱动，版权不属于本项目 |
| USB 抓包（`*.pcap`）、寄存器或固件 dump | 可能包含厂商可执行代码与设备唯一信息 |
| `MOK.priv`、`MOK.pem`、`MOK.der`、任何 `*.pem` 与 `*.priv` | 模块签名私钥 |
| SSH 私钥、`pass.txt`、`known_hosts` | 凭据 |
| 内部交接文档、测试机 IP、用户名、密码 | 隐私与安全 |
| 构建产物（`*.ko`、`*.o`、`*.mod*`、`Module.symvers`、`modules.order`） | 无意义且容易冲突 |

提交前可以这样自查：

```bash
git status --ignored --short | head -40     # 确认没有意外跟踪敏感文件
git diff --cached --stat                    # 确认改动范围
```

## 7. AI 辅助贡献

使用 AI 工具写代码是允许的，但需要遵守内核上游的既定约定
（`Documentation/process/coding-assistants.rst`）：

- AI 不能代签 DCO。`Signed-off-by` 只能由人类添加，因为 DCO 是法律声明，
  AI 无法承担相应责任。AI 生成的提交中不得出现 AI 署名的 `Signed-off-by`
- 责任在人。你需要对提交内容的正确性与许可合规性负全部责任，不要提交自己没有读懂、
  没有验证过的代码
- 如实标注。使用 AI 工具时，在提交信息末尾添加 trailer：

  ```
  Assisted-by: LLM <工具名>
  ```

  使用多个工具时可以写多行 `Assisted-by:`
- 验证要求不降低。AI 辅助的改动同样需要通过 checkpatch，同样需要实机证据

## 8. 许可与来源合规

向本仓库提交贡献，即表示你同意以 GPL-2.0-only 授权你的贡献。不要提交来源不明、
或与 GPL-2.0-only 不兼容的代码。

另外，请不要提交来自下列渠道的内容，即使是作为参考：

- 厂商 Windows 驱动或固件的反编译、反汇编产物，字符串表，导出表
- 任何受 NDA 或保密协议约束的资料，例如 datasheet、SDK、内部驱动源码
- 从非公开渠道（泄漏、破解包）获得的代码

本驱动是独立实现，只依据设备对外可观测的行为（USB 描述符、总线数据流）与公开的 rwnx
消息框架知识编写。保持这条边界对项目的长期安全最重要。
