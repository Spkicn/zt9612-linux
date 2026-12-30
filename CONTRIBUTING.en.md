# Contributing to zt9612

[简体中文](CONTRIBUTING.md) · **English**

## What to contribute

Reports in English or Chinese are welcome. Include the board, kernel, source commit,
local modifications and whether the adapter loaded, associated and obtained a lease.
For [Issue #1](https://github.com/Spkicn/zt9612-linux/issues/1), include a
[redacted timeline](TROUBLESHOOTING.en.md#issue1) around the first failure. Stop if the device becomes unresponsive.
Reports from A-MSDU and 802.1X environments and links to public vendor documentation are useful.

<a id="kmodlab"></a>

## Build and test

The main branch uses the kernel build system. From the repository root with matching
Linux headers installed, run the following checks.

```bash
make -C driver
make -C driver checkpatch
python3 ci/version_check.py
python3 ci/link_check.py
python3 ci/check_comments.py
```

For Windows and WSL2, the [test branch guide](https://github.com/Spkicn/zt9612-linux/blob/49f2a1a05532d49bcd923e1b06c6af4b127d2cc0/CONTRIBUTING.en.md#kmodlab)
describes the KmodLab profiles and synthetic tests in that checkout. Main does not ship
those profiles. A device-free load test cannot verify firmware, IPC or the radio.
Rebuild on the target and follow [hardware verification](INSTALL.en.md#verification).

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

Review the working tree and staged changes before committing.

```bash
git status --ignored --short | head -40
git diff --cached --stat
```

Exclude firmware, Windows packages, captures, dumps, signing material, credentials,
internal notes, real network identifiers and build products. Report security issues
[privately](SECURITY.en.md).

Contributions must be compatible with GPL-2.0-only. Keep this implementation independent.
Use observable device behavior and public rwnx information. Exclude vendor disassembly,
decompiled artifacts, string or export tables, confidential documents, SDKs and leaked code.
