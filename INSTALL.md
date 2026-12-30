# 安装与验收

**简体中文** · [English](INSTALL.en.md)

本页适用于 Linux 目标机上的 main 分支。首次安装请保留默认参数。
如已出现断连，请先[保存内核日志](TROUBLESHOOTING.md#issue1)。记录源码提交号和本地改动，单看模块版本号无法区分未发布补丁。

## 1. 确认设备和内核

在仓库根目录执行。以下命令以 Ubuntu 为例。

```bash
uname -r
sudo apt install build-essential linux-headers-$(uname -r) usbutils usb-modeswitch mokutil openssl iw ethtool python3
lsusb -d 350b:
mokutil --sb-state
```

内核至少为 6.12。确认 USB ID 是 `350b:f179`（光盘模式）或 `350b:9612`（网卡模式）。
其他型号见[设备清单](supported-device-IDs)。首次安装建议先取下网卡，等模块就绪再插入。
若已有旧模块在运行，请安排重启，避免反复装卸。

## 2. 准备固件和切换规则

从网卡配套驱动盘的安装目录或厂商取得 `zt9612_fw.bin` 和 `zt9612_settings.bin`。
如果光盘只有主固件和 INI，请先[准备配置块](firmware/README.md#只有主固件时如何准备配置块)。
[固件说明](firmware/README.md)列出了文件大小和校验值。将下方路径换成两个文件所在的目录。

```bash
sudo ./scripts/install-firmware.sh /path/to/firmware-dir
sudo ./scripts/setup-mode-switch.sh
```

第一条命令校验 SHA-256 并将文件安装到 `/lib/firmware/`。第二条安装 udev 规则，
插卡时自动从光盘模式切到网卡模式。规则只负责切换 USB 模式，驱动加载策略见下一节。
主分支的驱动安装脚本只核验主固件，请先用上述固件安装脚本核对两份文件。若只想切换一次，可在模块加载后对 `350b:f179` 执行 `sudo ./scripts/switch-to-wifi-mode.sh`。

## 3. 选择一种安装方式

安装脚本最后会执行 `dmesg -C` 并尝试加载模块。请先保存需要的旧日志。
它会重写 `/etc/modprobe.d/zt9612-blacklist.conf`，有自定义守卫的开发机请先备份，或用手动编译方式。

### 普通安装

```bash
sudo ./install-driver.sh
```

模块装到 `/lib/modules/$(uname -r)/extra/`。升级内核后需重新编译。
开启 Secure Boot 且首次注册 MOK 时，脚本会在导入后退出。重启完成注册后再运行同一命令。

### DKMS 安装

```bash
# 主分支的安装、卸载脚本会加载含 Bash 数组并引用 kernelver 的 dkms.conf。
sudo apt install dkms
sudo env kernelver="$(uname -r)" bash ./install-driver.sh --dkms
dkms status
```

DKMS 会在内核升级后自动重建模块，通常安装到 `updates/dkms/`。
请在干净的公开源码目录中操作，避免将内部资料或签名私钥复制到 DKMS 源码树。
使用 Secure Boot 时还需确认 DKMS 实际使用的签名密钥已注册。

### 手动编译

```bash
make -C driver
# 需要签名时，在安装前执行 make -C driver sign
sudo make -C driver install
sudo modprobe zt9612
```

`make -C driver help` 列出可用目标，可覆盖 `KVER`、`KSRC`（或 `KERNEL_SRC`）和 `JOBS`。
手动安装不写入黑名单，开发机应事先配置守卫。请勿同时保留手动安装和 DKMS 的两份模块。

### 开机与插卡

安装脚本默认写入 `blacklist zt9612`，阻止自动加载。重启后先执行 `sudo modprobe zt9612` 再插卡。
若另有 `install zt9612 /bin/true` 守卫，普通命令可能返回成功却没有加载。此时使用
`sudo modprobe --ignore-install zt9612`，并用 `lsmod` 确认。

`--enable-autoload` 会删除整个黑名单文件，包括其中的自定义守卫。
完整的开机自动加载流程仍待复验，开发期间请保留默认设置。

<a id="secure-boot"></a>

## 4. Secure Boot 与 MOK

若提示 `Key was rejected by service`，先检查 `mokutil --sb-state` 和 `modinfo -F signer zt9612`。
普通安装可按脚本提示生成并导入 MOK。手动操作时，仅在没有现成密钥的情况下执行以下命令。

```bash
(
    cd driver || exit 1
    umask 077
    openssl req -new -x509 -newkey rsa:2048 -keyout MOK.priv -outform DER -out MOK.der \
        -nodes -days 36500 -subj "/CN=zt9612 module signing/"
    openssl x509 -inform DER -in MOK.der -out MOK.pem
    sudo mokutil --import MOK.der
)
```

保存工作后重启，在 MOK Manager 中选择 **Enroll MOK** 并输入一次性密码。
回到 Linux 后用 `mokutil --test-key driver/MOK.der` 检查注册状态，再按所选方式签名安装。
妥善保管私钥，不要将含密钥的源码目录复制到外部构建环境。

### DKMS 补签

在 DKMS 3.0.11 上曾遇到安装后的 `.ko.zst` 缺少签名。优先检查 DKMS 签名配置。
若确认当前内核安装的是未签名的压缩模块，且已注册上述 MOK，可在仓库根目录执行一次补签。

```bash
(
    set -e
    kver=$(uname -r)
    ko="/lib/modules/$kver/updates/dkms/zt9612.ko.zst"
    tmp=$(mktemp -d)
    trap 'rm -f "$tmp/zt9612.ko"; rmdir "$tmp"' EXIT
    zstd -d "$ko" -o "$tmp/zt9612.ko"
    "/lib/modules/$kver/build/scripts/sign-file" sha256 driver/MOK.priv driver/MOK.pem "$tmp/zt9612.ko"
    sudo zstd -f -q "$tmp/zt9612.ko" -o "$ko"
    sudo depmod -a
    modinfo -F signer zt9612
)
```

需要 `zstd` 和当前内核的头文件。补签后 DKMS 可能提示构建和安装文件不同，重建后需再次检查签名。

## 5. 验收

```bash
modinfo -n zt9612
lsmod | grep zt9612
```

确认安装路径和加载状态后插入网卡。芯片只在切换后的短时间内接受固件。等待约 7 秒后检查以下各项。主分支自测直接收发 IPC，请在空闲时执行。

```bash
lsusb -d 350b:9612
sudo dmesg | grep zt9612 | tail -30
sudo python3 scripts/zt9612-devtest.py
iw dev
```

| 检查项 | 期望结果 |
|---|---|
| 固件与初始化 | 日志依次出现 `hello ack: yes`、`firmware loaded`、`MM_START_CFM received` 和 `M1+M2 done` |
| IPC | `/dev/zt9612` 存在，空闲时运行自测，显示「往返成功 2/2」且退出码为 0。加 `--seconds 20` 时还应显示「稳定性：4/4」。[异常处理](TROUBLESHOOTING.md#ipc) |
| 无线接口 | 用 `iw dev` 找到接口名，用 `ethtool -i 接口名` 确认 `driver: zt9612` |
| 联网 | 用网络管理器连接 WPA2-PSK 网络，确认获得地址并完成[网关和外网测试](TROUBLESHOOTING.md#ping) |

如果握手持续超时，请先[保存日志并恢复设备](TROUBLESHOOTING.md#recovery)。同一上电周期内不要反复下载固件。

## 卸载

```bash
sudo env kernelver="$(uname -r)" bash ./uninstall-driver.sh
```

脚本尝试移除对应版本的 DKMS 注册、当前内核的模块文件和黑名单，默认保留运行中的模块至重启。
固件和模式切换规则会保留。
