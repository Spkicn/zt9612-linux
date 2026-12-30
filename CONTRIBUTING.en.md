# Contributing to zt9612

[简体中文](CONTRIBUTING.md) · **English**

## What to contribute

Reports in English or Chinese are welcome. For [Issue #1](https://github.com/Spkicn/zt9612-linux/issues/1),
a successful comparison can be as useful as a failure. Stop testing if the device becomes unresponsive.

| Available setup | Useful evidence |
|---|---|
| Logs of a disconnect | [Extract a timeline](TROUBLESHOOTING.en.md#issue1) for the same port, covering about 30 seconds before and after the first failure. |
| Dedicated Linux test system and adapter | Hold kernel and AP constant. Compare association, beacons, packet loss and USB events with scan recovery off and on. |
| Source only | Run the [offline tests](#offline-tests) and add cases for untested behavior. |

Include the board, kernel, driver commit, modifications and results. Tests with A-MSDU-capable
APs and 802.1X environments are useful. Share links to public vendor documentation on
rate selection and RX metadata. Keep vendor files out of the repository.

<a id="kmodlab"></a>

## Develop on Windows with KmodLab

The examples use [KmodLab 0.14.0 beta](https://github.com/Spkicn/KmodLab) and Ubuntu
26.04 x86_64 under WSL2. Initial SDK setup needs network access and at least 1.5 GiB free.
Use trusted source and an unprivileged account because Kbuild executes project commands.
From the driver root in PowerShell, skip cloning if KmodLab is already a sibling.

```powershell
git clone https://github.com/Spkicn/KmodLab.git ..\KmodLab
wsl -l -v
# Set this if your WSL distribution has a different name.
# $env:KMODLAB_DISTRO = "Ubuntu-26.04"
..\KmodLab\kmodlab.cmd doctor
..\KmodLab\kmodlab.cmd test kmodlab.toml
```

VS Code's `Ctrl+Shift+B` runs the same test. [Shared tasks](.vscode/tasks.json) also offer a
build-only option. If the framework is elsewhere, invoke its launcher from the driver root.
On native Ubuntu 26.04, run `python3 -m kmodlab test ../zt9612-linux/kmodlab.toml`
from the KmodLab directory.

The [profile](kmodlab.toml) copies `driver/` to a temporary workspace and uses the existing
`obj-m += zt9612.o` entry. Keep firmware and keys out of that directory. The test skips installation.

| Stage | Required result |
|---|---|
| Build | `zt9612.ko` with a USB alias beginning `usb:v350Bp9612d` |
| QEMU | `KML_LOADED zt9612` and `KML_EXISTS /sys/bus/usb/drivers/zt9612` followed by `PASS test zt9612`, the kernel release and exit 0 |
| Hardware | [Rebuild on the Linux target](INSTALL.en.md), sign if needed and verify firmware, IPC, scanning, association and traffic. |

Without a device there is no probe, `/dev/zt9612` or wireless interface. See `report.html`,
`build.log` and `serial.log` in the run directory. Remove local paths and identifiers before sharing.

### Check local firmware and USB status

The [firmware profile](kmodlab-firmware.toml) needs KmodLab 0.10 or later.
For 0.9 use the standard profile. Supply both [firmware files](firmware/README.en.md).

```powershell
..\KmodLab\kmodlab.cmd --version
..\KmodLab\kmodlab.cmd test kmodlab-firmware.toml --firmware-dir "D:\local\firmware"
..\KmodLab\kmodlab.cmd usb
# Substitute the Windows bus ID shown above.
..\KmodLab\kmodlab.cmd usb --check 350b:9612 --windows-bus 1-3 --json
```

Expect two `KML_FIRMWARE_OK` entries after host and guest hash checks.
Without `--firmware-dir` the device-free test skips firmware. The USB checks are read-only.
An unshared device yields a nonzero result and `ready=false`. Review `issues` and `warnings`.
Avoid forcibly replacing the Windows driver.

Before testing physical hardware, arrange independent network access and a way to cut power.
Passthrough with the firmware profile requires `--firmware-dir` and `--require-bound`.
The framework waits for `/dev/zt9612`. Verify IPC and networking separately.

### Prepare a wireless test image only

Keep `--prepare-only` and replace the firmware path. Use `--offline` for cached dependencies.

```powershell
..\KmodLab\kmodlab.cmd test kmodlab-firmware.toml --prepare-only --firmware-dir "D:\local\firmware" --wifi-profile ..\KmodLab\examples\wifi\station.toml --usb 350b:9612 --require-bound --bidirectional
```

`PASS prepare` covers firmware checks, compilation and image creation. It does not boot
the guest, claim the adapter, prompt for a password or exchange traffic. Read the
[wireless test guide](https://github.com/Spkicn/KmodLab/blob/main/docs/station.md).
Keep local network parameters in `station.local.toml` and never put passwords in that file.
After Windows initializes an adapter, power cycle it before another firmware download.

### Select a kernel

```powershell
..\KmodLab\kmodlab.cmd build kmodlab.toml
..\KmodLab\kmodlab.cmd kernels --available
# Select cached kernels with wireless support.
..\KmodLab\kmodlab.cmd test kmodlab.toml --offline -k 7.0.0-34-generic -k 7.0.0-48-generic
```

If `modpost` reports undefined `ieee80211_*` symbols, use an Ubuntu generic kernel or
build a separate debug kernel with the [wireless configuration](ci/kmodlab-wifi.config).
Allow several extra GiB. Use the release printed after `Kernel ready` in the second command.

```powershell
..\KmodLab\kmodlab.cmd kernel-build --name zt9612 --config ci/kmodlab-wifi.config -j 4
..\KmodLab\kmodlab.cmd test kmodlab.toml -k 7.0.14-kml-zt9612 --offline --kmemleak
```

The fragment enables wireless support, cfg80211 and mac80211. `KML_KMEMLEAK_CLEAN`
means this scan found no suspected leak. Device removal, traffic and firmware failures
need separate tests.

## Offline tests

Use Python 3 and GCC with C11 support from the repository root. The fixtures use
synthetic inputs without hardware, vendor binaries or kernel headers.

```bash
python3 ci/test_fw_guard.py
python3 ci/test_add_if_guard.py
python3 ci/test_scan_probe_mode.py
python3 ci/test_devtest.py -v
python3 ci/test_issue1.py -v
```

These cover short transfers, timeouts, interface confirmation handling, scan policy,
IPC reply ordering and length, settings generation and log redaction. For boolean
parameters use `--param fw_guard=Y` or `--param fw_guard=N` to match sysfs output.
The [hardware startup checks](TROUBLESHOOTING.en.md#issue1) and [IPC self-test](TROUBLESHOOTING.en.md#ipc)
require the adapter. Public CI builds and local KmodLab runs have different coverage.

## Linux development and code style

Install [matching headers](INSTALL.en.md), then run `make -C driver` and `make -C driver checkpatch`.
Use kernel style, eight-column tabs, K&R braces and lowercase names with underscores.
Aim for 80–100 columns. Avoid splitting user-visible strings. Follow `.editorconfig`
and introduce no new checkpatch warnings. Use Chinese code comments. Keep Chinese and
English public guides in sync. Use the original filenames for Chinese and the
corresponding `*.en.md` filenames for English. The English changelog summarizes
releases and current development. Detailed experiment records remain in Chinese.

Add `SPDX-License-Identifier: GPL-2.0-only` to source files, using a block comment in headers
and placing the identifier after the shebang in scripts. The driver uses GPL-only symbols.

Only [zt9612.c](driver/zt9612.c) is compiled. `zt9612_fw.c` is reference material.

- `zt_boot()` reads the ZT container, transfers blocks, checks segment XOR16 and waits for startup.
- `zt_cmd()`, `zt_send()`, `zt_recv()` and `zt_run_init()` handle IPC. A WLAN header
  precedes little-endian length, type and payload. The host uses `src_id=100` in `lmac_msg`.
- `zt_tx_work()` builds TX descriptors and submits USB transfers. `zt_rx_inject()` delivers RX frames to mac80211.
- Use device-scoped logging, `jiffies` and `msecs_to_jiffies()`. Check `z->alive` before USB I/O.
  Follow `zt_disconnect()` for bounded teardown. The existing path uses `usb_poison_urb()`
  and a two-second limit, retaining the instance on timeout to avoid use-after-free.
- Do not call `usb_set_interface()` on this single-setting device. Wait for each matching IPC
  confirmation before sending the next request. Keep the five-second `0x05c2` heartbeat running.

## Commits and pull requests

Branch from `main` using `fix/…` or `feat/…`. Use one logical change per commit, an
imperative subject of at most 75 characters and a body wrapped at 75 columns.
Prefix the subject with `driver`, `scripts`, `docs`, `ci` or `build`.
Explain the problem, change and verification. CI must pass. For driver changes,
include redacted kernel logs and state clearly when hardware testing is pending.

Every commit requires human sign-off under the [Developer Certificate of Origin 1.1](https://developercertificate.org/).
Use `git commit -s` only if you can make that certification yourself. AI tools cannot sign
on your behalf. Add `Assisted-by: LLM <tool name>` for each tool used. Review the code,
licensing and test evidence personally. Hardware and style requirements still apply.

## Hardware precautions

1. Keep `blacklist zt9612` during development. Reboot to switch modules. Repeated unloading
   and loading has made systems unreachable.
2. Preserve existing logs before clearing the buffer with `sudo dmesg -C` for a controlled
   experiment. Save the complete run with `sudo dmesg > "$HOME/dmesg_$(date +%H%M%S).txt"`.
3. Prototype protocol changes in user space first. Change one variable per run. Check DHCP
   and [interface-bound large pings](TROUBLESHOOTING.en.md#ping) for data-path changes.
4. Cut power before another firmware download. A warm reboot or logical USB reset failed
   to revive a stalled adapter in testing. Read the [recovery precautions](TROUBLESHOOTING.en.md#recovery).

## Privacy and licensing

Inspect `git status --ignored --short` and `git diff --cached --stat`.
Exclude firmware, Windows packages, captures, dumps, signing material, credentials,
internal notes, real network identifiers and build products. Report security issues
[privately](SECURITY.en.md).

Contributions must be compatible with GPL-2.0-only. Keep this implementation independent.
Use observable device behavior and public rwnx information. Exclude vendor disassembly,
decompiled artifacts, string or export tables, confidential documents, SDKs and leaked code.
