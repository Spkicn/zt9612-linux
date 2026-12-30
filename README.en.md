# zt9612 Linux driver for ZT9612U USB Wi-Fi 6 adapters

[简体中文](README.md) · **English**

[![Build](https://github.com/Spkicn/zt9612-linux/actions/workflows/build.yml/badge.svg)](https://github.com/Spkicn/zt9612-linux/actions/workflows/build.yml)
[![Code style](https://github.com/Spkicn/zt9612-linux/actions/workflows/checkpatch.yml/badge.svg)](https://github.com/Spkicn/zt9612-linux/actions/workflows/checkpatch.yml)
[![License GPL-2.0-only](https://img.shields.io/badge/License-GPL--2.0--only-blue.svg)](LICENSE)

An independent, out-of-tree driver for ZTOP / ACEV100 adapters in station mode.
Run `lsusb -d 350b:`. If you see `350b:9612`, proceed with installation.
For `350b:f179`, configure USB mode switching first.

**[Install](INSTALL.en.md) · [Firmware](firmware/README.en.md) · [Connection drops](TROUBLESHOOTING.en.md#issue1) · [FAQ](FAQ.en.md) · [Contribute](CONTRIBUTING.en.md)**

## Project status

Latest release **0.3.2**. Hardware tests covered scans on 2.4 and 5 GHz, WPA2-PSK,
DHCP and Internet access. By default, mac80211 handles encryption in software (`key_en=2`).

| Symptom | What to do |
|---|---|
| Link drops after scanning while USB stays connected | [Compare scan recovery settings](TROUBLESHOOTING.en.md#issue1) on the development branch. Recovery is off by default. Offline tests cover missing confirmations. Reception still needs hardware testing. |
| The adapter disappears after a TX error and comes back | Save the [event timeline](TROUBLESHOOTING.en.md#issue1) through re-enumeration on the same port. The cause of the USB disconnect loop is unknown. |
| No wireless interface appears | Check [startup logs](INSTALL.en.md#verification). For repeated timeouts, stop retrying and follow the [recovery steps](TROUBLESHOOTING.en.md#recovery). |

See [unreleased changes](CHANGELOG.en.md#unreleased) for differences from the latest release.

### Measured throughput

Tests r42 and r42d on 2026-10-05 counted TCP bytes at the receiving peer.

| Band | Upload | Download |
|---|---|---|
| 2.4 GHz | 6.5–7.5 Mbit/s | Untested |
| 5 GHz | 12.7–14.9 Mbit/s | 18.5–20.4 Mbit/s |

The TX rate in `iw link` reflects host accounting. Bind traffic to the wireless
interface and count bytes received by the peer.

## Hardware and compatibility

Use **Linux 6.12 or later** and two vendor files. Check the [device list](supported-device-IDs).
The `350b:9101` and `350b:9611` devices are incompatible.

| Item | Details |
|---|---|
| Module | ZTOP ZT9612U V1.0, ACEV100, FCC ID `2BOBE-ZT9612UV10` |
| USB ID | `350b:f179` is the virtual CD. Only `350b:9612` binds to the driver. |
| [Firmware](firmware/README.en.md) | `zt9612_fw.bin` (219,076 bytes) and `zt9612_settings.bin` (212 bytes) |
| Hardware tests | Ubuntu 24.04 LTS, x86_64, `7.0.0-31-generic` and `7.0.0-34-generic` |
| CI builds only | `6.12.112`, `6.14.11`, `6.16.12` and `6.17.0-1022-azure` |
| Limits | WPA2-Enterprise is untested. AP mode, monitor mode, Bluetooth and 80 MHz channels are unsupported. |

## Install and verify

On Ubuntu, unplug the adapter first. From the repository root, replace the firmware path
with the directory containing both files. Save any logs you need before installing.
The installer clears the kernel log and attempts to load the module.

```bash
sudo apt install build-essential linux-headers-$(uname -r) usbutils usb-modeswitch mokutil openssl iw ethtool python3
sudo ./scripts/install-firmware.sh /path/to/firmware-dir
sudo ./scripts/setup-mode-switch.sh
sudo ./install-driver.sh
```

With Secure Boot enabled, complete [MOK enrollment and signing](INSTALL.en.md#secure-boot).
Check that `lsmod | grep zt9612` lists the module, then insert the adapter and wait about seven seconds.

```bash
sudo dmesg | grep zt9612 | tail -30
sudo python3 scripts/zt9612-devtest.py --execute
iw dev
```

Look for `firmware loaded` and `M1+M2 done`. The test should report `往返成功 2/2`
(two successful exchanges). Connect using your network manager. After rebooting,
run `sudo modprobe zt9612` before plugging in the adapter.
See [installation](INSTALL.en.md) for DKMS and removal.

> [!WARNING]
> Repeated module unloading and reloading has made test systems unreachable.
> Reboot to change modules. For persistent `-110` or `hello ack timeout` errors,
> save the logs and follow the [cold-start procedure](TROUBLESHOOTING.en.md#recovery).

## Develop on Windows

Place [KmodLab](https://github.com/Spkicn/KmodLab) alongside this repository.
With WSL2 and Ubuntu 26.04, run these commands from the repository root in PowerShell
or press `Ctrl+Shift+B` in VS Code.

```powershell
..\KmodLab\kmodlab.cmd doctor
..\KmodLab\kmodlab.cmd test kmodlab.toml
```

The [project profile](kmodlab.toml) uses [Kbuild](driver/Makefile) to compile
`zt9612.ko`, check the USB alias and verify loading and registration in QEMU.
No adapter or firmware is required. Run `python ci/test_devtest.py` for synthetic IPC tests.
See the [developer guide](CONTRIBUTING.en.md#kmodlab) for additional checks.

## Known issues and priorities

- Firmware block diagnostics and the optional `fw_guard` check are in development.
  USB passthrough timeouts need hardware investigation.
- Automatic loading at boot remains disabled pending further testing.
- Firmware station sessions and A-MPDU worked in hardware tests without a throughput gain.
  Sustained UDP load can trigger a firmware assertion. Keep `ampdu_en=0`.
- More results are needed for other kernels and boards, A-MSDU access points and 802.1X networks.
  [Three fixes](SECURITY.en.md#pending-fixes) remain on separate branches.

## Implementation and contributions

The [driver](driver/zt9612.c) loads firmware, initializes IPC and registers with mac80211.
Commands use EP8-OUT, reception uses EP4-IN and TX uses EP5-OUT. Each IPC request waits
for confirmation. A heartbeat runs every five seconds.
See [parameters and device interfaces](PARAMETERS.en.md) and the [sample configuration](zt9612.conf).

[Collect and redact logs](TROUBLESHOOTING.en.md) before opening an [issue](https://github.com/Spkicn/zt9612-linux/issues).
Report security concerns [privately](SECURITY.en.md). See [contributing](CONTRIBUTING.en.md)
and [release history](CHANGELOG.en.md).

## Origin and license

This independent implementation draws on observed USB behavior and the public
RivieraWaves rwnx message framework. AIC8800 drivers informed the layering.
The morrownr and lwfinger projects informed build and documentation choices.
The project has no vendor affiliation. It uses [GPL-2.0-only](LICENSE) and distributes
no vendor firmware, Windows drivers or decompiled material. Source references to
`docs/` and `re/` point to local research notes.
