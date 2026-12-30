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
| The link drops after a scan | [Check the scan timeline](TROUBLESHOOTING.en.md#issue1). Channel recovery is experimental and available only on the test branch. |
| The adapter disappears and returns | Save the first TX error and the USB events on that port. The cause of repeated disconnects is unknown. |
| No wireless interface appears | Check [startup logs](INSTALL.en.md#verification). For repeated timeouts, stop retrying and follow the [recovery steps](TROUBLESHOOTING.en.md#recovery). |

See [Issue #1](https://github.com/Spkicn/zt9612-linux/issues/1) for the reports and [release notes](CHANGELOG.en.md#unreleased) for the status of fixes.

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
Check that `lsmod | grep zt9612` lists the module, then insert the adapter and wait about seven seconds. The IPC test below sends requests to the adapter. Run it while idle.

```bash
sudo dmesg | grep zt9612 | tail -30
sudo python3 scripts/zt9612-devtest.py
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

## Development and testing

Build the module with `make -C driver` on Linux. See [contributing](CONTRIBUTING.en.md).
The [test branch](https://github.com/Spkicn/zt9612-linux/blob/49f2a1a05532d49bcd923e1b06c6af4b127d2cc0/CONTRIBUTING.en.md#kmodlab) also provides KmodLab profiles for build, load and registration checks without hardware.

## Known issues and priorities

- For firmware timeouts, [check the failing stage](TROUBLESHOOTING.en.md#issue1) before retrying.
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
