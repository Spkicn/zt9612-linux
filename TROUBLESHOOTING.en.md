# Troubleshooting and recovery

[简体中文](TROUBLESHOOTING.md) · **English**

Save the Linux logs **before reinstalling**. The installer clears the kernel log. Run this command from the repository root.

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

[Issue #1](https://github.com/Spkicn/zt9612-linux/issues/1) includes reports of both lost
association and repeated USB enumeration. Save the raw output locally for one boot.

```bash
sudo dmesg --time-format=raw > zt9612-kernel.log
grep -E 'zt9612|USB disconnect|idVendor=350b' zt9612-kernel.log
```

Use a fresh filename to preserve earlier runs. Review the first error and the events
on the **same port**, including about 30 seconds on either side. Remove identifiers
and credentials before sharing. Missing lines may reflect log rotation.

| What happens first | What to check |
|---|---|
| `hello ack: yes` followed by `bulk OUT failed (-110)` and `firmware boot failed: -110` | The ROM answered but firmware startup failed. Save the log and power cycle the adapter. Check that a VM actually sees `350b:9612`. |
| `assoc=1`, a scan, then `assoc=0` while USB remains present | Record `scan: 开始` (start), `scan: 结束` (end), any missing confirmations and the beacon and RX counts from `iw dev INTERFACE station dump`. A single association snapshot is inconclusive. |
| `tx: bulk OUT 失败` followed by `USB disconnect` and enumeration | Stop and record the first error, such as `-110` or `-71`, and the order of USB IDs. Initial CD-to-Wi-Fi switching can also produce a disconnect. |

For `no settings firmware, skipping`, check [both firmware files](firmware/README.en.md).
The cause of repeated USB disconnects is unknown. A channel confirmation alone cannot
prove reception resumed.

**Test branch only.** Main has no `scan_restore` option or event-summary utility.
The [separate test instructions](https://github.com/Spkicn/zt9612-linux/blob/49f2a1a05532d49bcd923e1b06c6af4b127d2cc0/TROUBLESHOOTING.en.md#issue1) cover both.
On a dedicated test machine, keep the kernel, firmware and AP fixed. Compare separate
boots with recovery off and on. If stable, observe at least 120 seconds and three scans,
including [interface-bound pings](#ping). Stop at the first timeout, drop or kernel warning.

<a id="ipc"></a>

## IPC self-test

The main branch test sends requests to `/dev/zt9612` immediately. Run only while idle,
before scanning or associating. Do not run concurrent readers.

```bash
sudo python3 scripts/zt9612-devtest.py --seconds 20
```

Check for `往返成功 2/2` (two basic replies) and `稳定性：4/4` (four follow-up replies).
The exit code only reflects the basic test. Check the extended count separately.
On timeouts, preserve logs and avoid repeated attempts. Remove MAC addresses and reply
payloads before sharing. A successful exchange still requires a separate connectivity test.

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

Report packet loss, average latency and `mdev` for both targets. Include the kernel,
band, channel, distance and test environment. After a firmware assertion, power cycle
the adapter and check the defaults `ampdu_en=0`, `sta_add_en=0`, `key_en=2` and `agg_pred_us=0`.

## Report a problem

Remove MAC addresses, SSIDs, interface names, hostnames, IP addresses and credentials.
Include kernel, installation method, reproduction steps and a reviewed summary in
[Issues](https://github.com/Spkicn/zt9612-linux/issues). Keep firmware, keys and raw
captures private. Use [private reporting](SECURITY.en.md) for security issues.
