# Security policy

[简体中文](SECURITY.md) · **English**

## Trust boundary

This driver runs in kernel space. The device controls its USB descriptors, messages and
response lengths. The driver must validate those inputs independently, even when known
firmware normally returns valid data. The scenario considered here involves local physical
access to connect a modified or malfunctioning adapter. Checks should preserve normal behavior.

## Supported versions

During the experimental 0.x series the project maintains the latest code on `main`.

## Reporting a vulnerability

Use **Security → Report a vulnerability** on GitHub. Keep details out of public issues.
If you cannot use private reporting, open an issue asking only for a private contact.

Include the affected commit or release, steps to reproduce, impact (for example a crash,
privilege escalation or data exposure) and any suggested remedy. The project credits
confirmed reports in release notes and the changelog unless you prefer anonymity.

## Common operational problems

For out-of-tree kernel taint (`O`), Secure Boot signature errors or firmware handshake
timeouts, see [installation](INSTALL.en.md) and [troubleshooting](TROUBLESHOOTING.en.md).
If you suspect a security impact, report it privately.

## Pending fixes

These separate branches passed compilation. Each still needs firmware, IPC and mac80211
hardware regression tests. See the [original records for r60–r62](CHANGELOG.md#unreleased).

| Area | Branch | Required hardware evidence |
|---|---|---|
| IPC response length | `fix/cfm-resp-cap` | Initialization and IPC exchanges |
| Double free on aggregation errors | `fix/agg-double-free` | Association and data transfer |
| Work requeued during disconnect | `fix/teardown-work-rearm` | Removal and cleanup |

A QEMU load test without an adapter does not exercise these paths.
