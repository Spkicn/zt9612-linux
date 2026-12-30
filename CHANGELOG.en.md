# Release notes

[简体中文](CHANGELOG.md) · **English**

This English summary covers user-visible changes and all published releases.
The [Chinese changelog](CHANGELOG.md) contains the full experiment history, measurements and corrections.

## Unreleased

- Station sessions and A-MPDU worked in hardware tests without a measured throughput gain.
  Sustained UDP under aggregation can trigger firmware assertions. Leave aggregation off.
  See [measured throughput](README.en.md#measured-throughput).
- Three [pending fixes](SECURITY.en.md#pending-fixes) for IPC, aggregation errors and
  disconnect cleanup are on separate branches and still need hardware testing.
- [Issue #1](TROUBLESHOOTING.en.md#issue1) remains open. Channel restoration and additional
  diagnostics are available only on the [test branch](https://github.com/Spkicn/zt9612-linux/blob/49f2a1a05532d49bcd923e1b06c6af4b127d2cc0/CHANGELOG.en.md#unreleased).
  Main retains its existing driver behavior.

## Published releases

| Release | Date | Main change |
|---|---|---|
| [0.3.2](CHANGELOG.md#release-032) | 2026-09-27 | Fixed a 988-byte TX limit that dropped full-size frames. The 1472-byte IPv4 ping test went from complete loss to zero loss. |
| 0.3.1 | 2026-09-27 | Corrected the scan band flag to restore 5 GHz operation. |
| 0.3.0 | 2026-09-27 | Increased the RX buffer from 1024 to 2048 bytes to receive larger packets. |
| 0.2.0 | 2026-09-24 | Added station operation, association, data transfer and WPA2-PSK. The 5 GHz issue was corrected in 0.3.1. |
| 0.1.0 | 2026-09-24 | Initial public snapshot with firmware loading and IPC verified on hardware. mac80211 registration was unverified. |
