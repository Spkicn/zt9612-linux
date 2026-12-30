# Module parameters and debugging interfaces

[简体中文](PARAMETERS.md) · **English**

Use the defaults for normal operation. See the [sample configuration](zt9612.conf)
and [change history](CHANGELOG.en.md#unreleased) before experimenting.
Reboot to change load-time options. Writable diagnostics such as `rx_debug` can be
set in sysfs. Device operations require a [Linux installation](INSTALL.en.md) with hardware.

```bash
lsmod | grep zt9612
ls -l /dev/zt9612
grep -H . /sys/module/zt9612/parameters/*
```

## Parameters

### Firmware and scanning

| Parameter | Default | Effect |
|---|---|---|
| `do_boot` | 1 | Download firmware. Set to `0` to reuse running firmware and perform IPC initialization only. |
| `fw_guard` | 0 | Opt in at load time to validate the known ROM handshake, write lengths, segment replies and boot notification. Other ROMs may differ. |
| `add_if_guard` | 0 | At load time, enable length and status checks on `MM_ADD_IF`. Stop initialization on failure. Pending hardware verification. |
| `do_init` | 1 | Run synchronous initialization after download. Set to `0` for firmware download only. |
| `scan_probe` | 0 | For active requests (`n_ssids > 0`), use `0` for no probe, `1` for a driver-built broadcast probe or `2` for the vendor probe. Passive requests, unknown channels, `NO_IR` and `RADAR` suppress probes. An empty SSID is a wildcard. Directed probes remain unsupported. The new checks need hardware tests. |
| `scan_restore` | 0 | At load time, set to `1` to attempt a return to the associated channel after scanning. Disassociation clears the target. A failed channel switch or final command still aborts a scan that started with a recovery target. Read back `Y` or `N` in sysfs. |

### Stations and keys

| Parameter | Default | Effect |
|---|---|---|
| `sta_add_en` | 0 | Send `MM_STA_ADD_REQ` after association to obtain a station ID. No throughput gain observed in isolation. |
| `sta_add_fmt` | 7 | Station payload layout. `7` preserves rates, AID and BSSID and clears three unknown masks. `5` matches a capture. Formats `1` and `2` caused firmware faults. `13` and `14` caused request or data failures. |
| `sta_del_en` | 0 | Deleting the station at disconnect can break encrypted unicast after reconnect. Leave disabled. |
| `sta_reuse` | 1 | Reuse the station ID for the same BSSID. Set to `0` to request a new one. |
| `vendor_seq_en` | 0 | Replay additional vendor configuration after `STA_ADD_CFM`. |
| `key_en` | 2 | `2` selects mac80211 software encryption. `0` disables the key path. The experimental firmware path (`1`) accepted keys but sent unencrypted data in testing. |
| `key_rx_en` | 0 | RX handling after key installation. `0` passes frames unchanged. `1` strips IV and MIC and marks frames decrypted. `2` and `3` change flags only. |

### TX and descriptors

| Parameter | Default | Effect |
|---|---|---|
| `tx_ep` | 5 | USB TX endpoint number. |
| `tx_prep` | 1 | Replay the vendor enable sequence before switching channels. |
| `tx_variant` | 0 | Experimental TX frame variant. |
| `tx_status` | 0 | Report TX status to mac80211. This changes accounting without improving measured throughput. |
| `tx_status_probe` | 100 | Simulate one ACK every N frames when reporting status. Other frames count as failures. Unsuitable for measuring loss. |
| `tx_staidx` | 1 | Write a valid station ID at descriptor offset `+0x09` for encrypted unicast. `0` uses `0xff`. |
| `tx_staid4b` | 0 | Use `00 staid 05 00` for the first four bytes of eligible descriptors. The descriptor remains 28 bytes long. |
| `tx_desc_mask` | 0 | Select experimental encrypted unicast fields. Leave at `0` to avoid DHCP failures. |
| `vendor_tmpl` | 0 | Use vendor constants at `+0x02..+0x1b` for encrypted unicast and write the frame's 802.11 sequence number at `+0x0e`. |

### Bandwidth and aggregation

| Parameter | Default | Effect |
|---|---|---|
| `ht_cap_enable` | 0 | Advertise HT20 at 5 GHz. Required for A-MPDU sessions. No throughput gain by itself. |
| `ht_width40` | 0 | Advertise HT40 with `ht_cap_enable`. Leave disabled. Test r43 saw reduced throughput and USB re-enumeration. |
| `ampdu_en` | 0 | Experimental A-MPDU. Requires `ht_cap_enable`. Long TCP tests showed no improvement. Sustained UDP can trigger firmware assertions. |
| `ba_add_fmt` | 0 | `MM_BA_ADD_REQ` layout. `0` uses eight bytes and `1` uses seven. Switching layouts did not prevent assertions. |
| `agg_block` | 0 | Keep the block ACK session but send individual MPDUs to isolate session setup. |
| `agg_stride` | 1608 | Bytes per nonfinal aggregate slot. Set to `0` for compact packing. |
| `agg_max_xfers` | 1 | Maximum aggregation attempts per session before reverting to single frames. `0` means unlimited. |
| `agg_min_len` | 1549 | Minimum eligible MPDU size in bytes. Lowering this can trigger firmware assertions. |
| `agg_max_units` | 3 | Maximum units per USB transfer, based on observed vendor traffic. |
| `agg_gap_us` | 0 | Minimum interval between aggregate transfers in microseconds. `0` removes the limit. |
| `agg_pred_us` | 0 | Switch temporarily to single frames when transfer time reaches this many microseconds. `0` disables prediction. Only 3000 was tested in [r44](CHANGELOG.md#r44). |
| `agg_pred_cool_ms` | 100 | Cooldown in milliseconds when `agg_pred_us > 0`. |

### Logging and diagnostics

| Parameter | Default | Effect |
|---|---|---|
| `rx_debug` | 0 | Log lengths of the next N received USB transfers. Look for `rxdbg`. |
| `ntf_log` | 0 | Log EP2-IN notifications. The tested adapter has no such endpoint. |
| `tx_dump` | 0 | Log length, frame control, aggregation eligibility and sequence number of the first N TX frames. |
| `tx_diag` | 0 | Record legacy TX, TXQ, wakeup, worker and aggregation counters. |
| `agg_dump` | 0 | Hex-dump the first N aggregate transfers for comparison. Keep raw data private. |

## Device interfaces

Wait for the matching confirmation after each IPC request before sending another.

| Interface | Behavior |
|---|---|
| `write()` | Sends one complete `"WLAN" + u16 hlen + u16 type + payload` frame to EP8-OUT. |
| `read()` | Returns one full frame. Blocks for up to three seconds unless using `O_NONBLOCK`. |
| `poll()` | Wait for readability using `select()` or `poll()`. |
| `ZT_IOC_TXRAW` ioctl | Sends a complete WLAN frame to the TX endpoint to test descriptors and timing without reloading. |
| debugfs `zt9612/tx_raw` | Write-based equivalent. With `lockdown=integrity` debugfs writes are blocked. |

## Inspect RX transfer lengths

Set the sample count, perform a download, then read the kernel log.

```bash
sudo sh -c 'echo 2000 > /sys/module/zt9612/parameters/rx_debug'
# Perform the download here.
sudo journalctl -k --since '-2 min' | grep rxdbg
```

## Kernel taint flags

An out-of-tree module sets `O` and an unsigned module can also set `E`.
A nonzero `/proc/sys/kernel/tainted` value can therefore be expected.
`P` indicates a proprietary module. This driver is GPL-compatible.
