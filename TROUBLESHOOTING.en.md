# Troubleshooting and recovery

[简体中文](TROUBLESHOOTING.md) · **English**

Save the Linux logs **before reinstalling**. The installer clears the kernel log.
For a KmodLab build or guest failure, check the run's `build.log` and `serial.log`
and the [developer guide](CONTRIBUTING.en.md#kmodlab).

```bash
sudo ./scripts/collect-debug-info.sh
```

This reads system state and writes `zt9612-debug-<timestamp>.txt` in the current directory,
including the last 200 kernel log lines. Keep the original private.

## Find the failing stage

| Symptom | Next check |
|---|---|
| No `350b:` entry | Check the USB port, connection and model with `lsusb`. |
| Only `350b:f179` | Load the module and check the [mode switch rule](INSTALL.en.md). |
| Missing file or hash mismatch | Verify [both firmware files](firmware/README.en.md) and reinstall them. |
| `Key was rejected by service` | Check `mokutil --sb-state`, `modinfo -F signer zt9612` and [MOK enrollment](INSTALL.en.md#secure-boot). |
| `modprobe` succeeds but `lsmod` is empty | Check for `install zt9612 /bin/true`. When ready to load, use `sudo modprobe --ignore-install zt9612`. |
| An older build loads | Compare `modinfo -n zt9612` and `dkms status`. Keep one copy in either `extra/` or `updates/dkms/`. Reboot to switch. |
| Repeated `hello ack timeout`, `can't set config #1`, `-110` or `Entity not found` | Stop retrying. The ROM download window may have closed. See [recovery](#recovery). |
| `assert`, `macif.c` or `scm_admin` | Save the logs and parameters. After power cycling, retest with default settings, including aggregation and station sessions disabled. |
| `M1+M2 done` but no connection | Check [IPC](#ipc), `iw dev`, `ethtool -i INTERFACE`, association, keys and DHCP. |
| `WARNING:`, `BUG:`, `Oops` or `Call Trace` | Stop testing. Save at least 20 lines on either side and the steps to reproduce. |
| Empty or inaccessible logs | Check access using `sudo dmesg`. |

<a id="issue1"></a>

## Drops after background scans and repeated USB reconnects

Both symptoms appear in [Issue #1](https://github.com/Spkicn/zt9612-linux/issues/1).
From the repository root, extract a summary of the current boot.

```bash
sudo dmesg --time-format=raw | python3 scripts/zt9612-events.py
```

The script numbers ports in order of appearance. Read one port at a time, starting with
the first failure. Log rotation can hide earlier events. The labels below match the script's output.

| Event sequence | Interpretation |
|---|---|
| `固件握手收到应答` then `固件写入失败` or `固件启动失败` | The handshake succeeded but startup failed. Record the step, block number and error code. |
| `已关联`, `扫描开始`, then `切频未收到确认` or `扫描中止` | Association, scan start, then missing channel confirmation or aborted scan. Check beacon counters and whether `工作信道收到确认` appeared. |
| TX failure after connecting, `USB 断开`, then `枚举` on the same port | USB disconnected and enumerated again. Preserve the full sequence even if the working channel was acknowledged earlier. |

`已关联` (associated) and `未关联` (unassociated) are snapshots and can repeat.
A lone unassociated entry does not prove a drop. Switching from virtual CD to Wi-Fi can
also cause an expected disconnect at startup.

### Save a summary outside a VM

If the guest may freeze, start collection from the host before inserting the adapter.
This PowerShell 7 example assumes a configured SSH alias `ubuntu24` and access to
`journalctl -k -n 1` in the guest. Choose an unused filename.

```powershell
ssh ubuntu24 "journalctl -k -t kernel -n 0 -f -o short-monotonic --no-hostname --no-pager" | python -X utf8 scripts/zt9612-events.py --save usb-events.txt
```

Only recognized fields are saved and flushed per event. Events still in transit can be lost
when SSH disconnects. Use authorized log access and keep passwords out of command lines.

### Firmware startup failures

`hello ack: yes` followed by `bulk OUT failed (-110)` and `firmware boot failed: -110`
indicates a download-stage failure. Save the logs and cut device power before retesting.
In VMware, confirm the guest sees `350b:9612`. A virtual hub alone does not establish
passthrough. If SSH drops, retain `vmware.log` locally and compare it with the guest timeline.
Scan recovery cannot affect this stage.

The development driver logs write steps and lengths (`fw out`), one-based block numbers
(`fw block`) and segment confirmation failures (`fw ack`). A USB byte count describes
the host transfer. It cannot establish what the device processed.

Only on a known ROM, compare the default with `fw_guard=1`, changing nothing else.
With the adapter unplugged on a separately booted test machine, run
`sudo modprobe --ignore-install zt9612 fw_guard=1` and check that
`/sys/module/zt9612/parameters/fw_guard` reads `Y` before insertion.
Stop on failure, save logs and return to defaults on a fresh boot.

| Diagnostic | Meaning |
|---|---|
| Unexpected handshake or segment response, `-71` | The driver can return `-EPROTO` for a format, length or address mismatch. Other ROMs may differ. |
| Segment confirmation `-5` | The status field was nonzero. |
| Write failure `-121` | Check `sent` for a short transfer. |
| `等待固件启动通知超时` | No matching startup notification arrived after RUN. IPC initialization has not begun. |

### USB re-enumeration after connection

If TX reports `-110` (timeout) or `-71` (protocol error) followed by re-enumeration,
stop testing. Record the full order, including `350b:f179` and `350b:9612` when present.
`sent` shows transferred/requested bytes, `scan` indicates scan activity and `hb_age_ms`
is time since the last successful host heartbeat send, initially measured from RX startup.

If you see `no settings firmware, skipping`, [prepare the settings block](firmware/README.en.md#settings).
Use a clean build, the same kernel and AP, both files and defaults for the first comparison.
Keep about 30 seconds before and after the first error. USB failures have also been reported
after channel restoration. Their cause remains open.

### USB remains present but beacons stop after a scan

On a separate test machine compare `scan_restore=0` and `scan_restore=1` with the
same firmware files, kernel, AP and other settings. Cold boot separately for each run.
Load before insertion. The enabled run uses the following commands.

```bash
sudo modprobe --ignore-install zt9612 scan_restore=1
cat /sys/module/zt9612/parameters/scan_restore
```

Expect `Y` for enabled and `N` for the control. If stable, observe the same AP for at least
120 seconds and three background scans. Compare changes in `beacon rx` and `rx packets`
from `iw dev INTERFACE station dump` and [interface-bound pings](#ping).
A confirmation alone cannot establish restored reception.

A scan with a saved channel cancels a pending return when it observes disassociation.
A channel switch or final command failure still aborts that scan. Time spent off-channel
can still cause loss. Stop at the first timeout, drop or kernel warning. Save logs,
[power cycle](#recovery) and return to defaults.

<a id="ipc"></a>

## IPC self-test stops

Run `sudo python3 scripts/zt9612-devtest.py --execute --seconds 20` while idle before
scanning, associating or generating traffic. Other readers of `/dev/zt9612` and scans
share the same receive queue.

- `请求前已有旧确认` and `接收队列持续繁忙` indicate a stale reply or busy queue before writing. Check for competing readers.
- On timeout, disconnection, malformed replies or a failed MAC query, preserve the error and kernel log. Avoid retry loops.
- Expect `往返成功 2/2` for the basic check and `稳定性：4/4` with exit 0 for the extended run. Test connectivity separately.

<a id="recovery"></a>

## Recover an unresponsive device

The ROM accepts firmware briefly after a mode switch. Repeated downloads or a firmware
assertion can stall the device. If it returns to CD mode after working normally, check
whether the five-second heartbeat stopped.

> [!WARNING]
> Repeated `rmmod` and `insmod` cycles have made machines unreachable.
> Reboot to switch modules. A warm reboot, logical USB reset or driver rebind
> did not revive a fully stalled adapter in testing.

The test system recovered by cutting USB power in S5 and waking via RTC.
**This shuts down the whole computer.** Save work first. Confirm the board supports
wake from S5 and arrange another way to power on before proceeding.

```bash
sudo rtcwake -m no -s 180 && sudo systemctl poweroff
```

After waking, verify [module loading](INSTALL.en.md). The default blacklist still applies.
If the board supplies USB power in S5, unplug the adapter and reconnect after the module is ready.

<a id="ping"></a>

## Slow or unstable connection

Identify the interface with `iw dev` and `ethtool -i INTERFACE`. Replace the placeholder
below. If there is no gateway, check DHCP and routing. Verify the route when wired
and wireless interfaces share a subnet.

```bash
IFACE=YOUR_WIFI_INTERFACE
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

Compare gateway and Internet latency and loss. External ICMP may be filtered.
The 1472-byte test assumes IPv4 and MTU 1500. Changing MTU can briefly disrupt association.
Measure [peer throughput](README.en.md#measured-throughput) rather than relying on
`iw link` or USB completion times. The historical 95.3 Mbit/s local sink result used
a different measurement. Keep `ampdu_en=0`. Sustained UDP with aggregation can cause
assertions and USB re-enumeration. See [experimental settings](PARAMETERS.en.md).

## Report a problem

Remove MAC addresses, SSIDs, interface names, hostnames, IP addresses and credentials.
Include kernel, installation method, reproduction steps and a reviewed summary in
[Issues](https://github.com/Spkicn/zt9612-linux/issues). Keep firmware, keys and raw
captures private. Use [private reporting](SECURITY.en.md) for security issues.
