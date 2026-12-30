# Installation and verification

[简体中文](INSTALL.md) · **English**

Run these steps on the target Linux machine using the main branch. Start with default parameters.
If you already see disconnects, [preserve logs](TROUBLESHOOTING.en.md#issue1) before reinstalling.
Include the source revision and any local edits in reports. Different builds may share a version.

## 1. Identify the adapter and kernel

Run these Ubuntu examples from the repository root.

```bash
uname -r
sudo apt install build-essential linux-headers-$(uname -r) usbutils usb-modeswitch mokutil openssl iw ethtool python3
lsusb -d 350b:
mokutil --sb-state
```

Use Linux 6.12 or later. Look for `350b:f179` (virtual CD) or `350b:9612` (Wi-Fi).
See the [device list](supported-device-IDs). Unplug the adapter until the module
is ready. If an older module is running, plan a reboot to switch builds.

## 2. Install firmware and mode switching

Obtain both binaries from the vendor or driver installation directory.
If you only have the main image and an INI, [prepare the settings block](firmware/README.en.md#settings).
Replace the example path with the directory containing both files.

```bash
sudo ./scripts/install-firmware.sh /path/to/firmware-dir
sudo ./scripts/setup-mode-switch.sh
```

The first command verifies SHA-256 and installs both files in `/lib/firmware/`.
The second installs a udev rule to switch the virtual CD to Wi-Fi mode on insertion.
The main branch driver installer checks only the main image. Use the firmware installer above to verify both files.
For a one-time switch, load the module first, then run `sudo ./scripts/switch-to-wifi-mode.sh`
while the device shows `350b:f179`.

## 3. Choose one installation method

The installer clears the kernel log with `dmesg -C` and attempts to load the module.
It rewrites `/etc/modprobe.d/zt9612-blacklist.conf`. Save logs and back up custom rules
first, or use the manual method.

### Standard installation

```bash
sudo ./install-driver.sh
```

This installs into `/lib/modules/$(uname -r)/extra/`. Rebuild after kernel upgrades.
The installer exits after a first MOK import. Reboot to enroll the key and run the command again.

### DKMS

```bash
# The main branch sources dkms.conf, which uses Bash arrays and kernelver.
sudo apt install dkms
sudo env kernelver="$(uname -r)" bash ./install-driver.sh --dkms
dkms status
```

DKMS rebuilds the module after kernel upgrades, usually under `updates/dkms/`.
Use a clean public tree to avoid copying private notes or signing keys.
With Secure Boot, verify that the key DKMS actually uses is enrolled.

### Manual build

```bash
make -C driver
# If required, run make -C driver sign before installation.
sudo make -C driver install
sudo modprobe zt9612
```

Run `make -C driver help` for targets. You can override `KVER`, `KSRC` (or `KERNEL_SRC`)
and `JOBS`. Manual installation leaves blacklist configuration to you. Keep only one
installed copy. Mixing DKMS and manual builds can load an older module.

### Boot and insertion order

The installer writes `blacklist zt9612` by default. After booting, run `sudo modprobe zt9612`
before insertion. A separate `install zt9612 /bin/true` rule can return success without loading.
In that case use `sudo modprobe --ignore-install zt9612` and verify with `lsmod`.

`--enable-autoload` deletes the entire blacklist file, including custom rules.
Keep the default during development. The full automatic boot path still needs testing.

<a id="secure-boot"></a>

## 4. Secure Boot and MOK

For `Key was rejected by service`, check `mokutil --sb-state` and `modinfo -F signer zt9612`.
Follow the installer's prompts or use this manual procedure **only if you have no existing key**.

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

Save your work and reboot. Select **Enroll MOK** in MOK Manager and enter the one-time
password. Back in Linux, verify with `mokutil --test-key driver/MOK.der`. Sign and install
using the chosen method. Protect the private key. Keep it out of source directories copied to build environments.

### Signing a compressed DKMS module

An installation with DKMS 3.0.11 produced an unsigned `.ko.zst`. Check the DKMS signing
configuration first. Use this one-time workaround only if the installed module for this kernel
is unsigned and compressed, and you enrolled the key above. It requires `zstd` and matching headers.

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

DKMS may flag a difference between built and installed copies. Check signatures again after rebuilding.

<a id="verification"></a>

## 5. Verify the installation

```bash
modinfo -n zt9612
lsmod | grep zt9612
```

Confirm the path and loaded module before inserting the adapter. Its ROM accepts firmware
only briefly after switching modes. Insert it, wait about seven seconds and run these checks while idle. The IPC test sends requests immediately.

```bash
lsusb -d 350b:9612
sudo dmesg | grep zt9612 | tail -30
sudo python3 scripts/zt9612-devtest.py
iw dev
```

| Check | Expected result |
|---|---|
| Initialization | `hello ack: yes`, `firmware loaded`, `MM_START_CFM received` and `M1+M2 done` in order |
| IPC | `/dev/zt9612` exists. The test reports `往返成功 2/2` and exits 0. With `--seconds 20`, also look for `稳定性：4/4`. See [IPC troubleshooting](TROUBLESHOOTING.en.md#ipc). |
| Interface | Find its name with `iw dev`. Confirm `driver: zt9612` with `ethtool -i INTERFACE`. |
| Connectivity | Join a WPA2-PSK network, check the assigned IP address and [test the gateway and Internet](TROUBLESHOOTING.en.md#ping). |

If the handshake keeps timing out, [save logs and recover](TROUBLESHOOTING.en.md#recovery).
Do not repeat firmware downloads in the same power cycle.

## Uninstall

```bash
sudo env kernelver="$(uname -r)" bash ./uninstall-driver.sh
```

The script attempts to remove the matching DKMS registration, current kernel's module files
and blacklist. By default the running module remains until reboot. Firmware and mode-switching rules stay in place.
