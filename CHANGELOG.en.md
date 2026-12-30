# Release notes

[简体中文](CHANGELOG.md) · **English**

This English summary covers user-visible changes and all published releases.
The [Chinese changelog](CHANGELOG.md) contains the full experiment history, measurements and corrections.

## Unreleased

- Associated scans can optionally return to their starting channel with `scan_restore=1`.
  When a scan began with a recovery target, losing association clears the target but
  no longer hides channel switch or final command failures. The default remains off.
  Hardware testing is pending. The [USB reconnect loop](TROUBLESHOOTING.en.md#issue1)
  remains unexplained.
- Passive requests suppress probe transmissions even with `scan_probe=1` or `2`.
  The driver saves the mode per request and skips unknown, `NO_IR` and `RADAR` channels.
  Directed probes are still unsupported.
- Optional `fw_guard` checks known ROM responses and transfer sizes. Optional
  `add_if_guard` stops initialization on invalid or rejected interface creation replies.
  Both default to off and need hardware testing.
- Startup and TX diagnostics now identify the stage and transfer context.
  The [event summary](scripts/zt9612-events.py) tracks association, failed scans and
  USB events by port. The [settings helper](firmware/README.en.md#settings) verifies the
  main image before creating the known settings block.
- [KmodLab profiles](CONTRIBUTING.en.md#kmodlab) and synthetic tests support offline checks.
  Device-free loading verifies registration. The three [pending fixes](SECURITY.en.md#pending-fixes)
  remain on separate branches.
- Station sessions and A-MPDU worked on hardware without measured throughput gains.
  Keep aggregation disabled for normal use. See [current performance](README.en.md#measured-throughput).

## Published releases

| Release | Date | Main change |
|---|---|---|
| [0.3.2](CHANGELOG.md#release-032) | 2026-09-27 | Fixed a 988-byte TX limit that dropped full-size frames. The 1472-byte IPv4 ping test went from complete loss to zero loss. |
| 0.3.1 | 2026-09-27 | Corrected the scan band flag to restore 5 GHz operation. |
| 0.3.0 | 2026-09-27 | Increased the RX buffer from 1024 to 2048 bytes to receive larger packets. |
| 0.2.0 | 2026-09-24 | Added station operation, association, data transfer and WPA2-PSK. The 5 GHz issue was corrected in 0.3.1. |
| 0.1.0 | 2026-09-24 | Initial public snapshot with firmware loading and IPC verified on hardware. mac80211 registration was unverified. |
