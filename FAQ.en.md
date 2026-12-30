# Frequently asked questions

[简体中文](FAQ.md) · **English**

## Devices and features

### Will any adapter labeled Wi-Fi 6 work?

Check the [USB ID](supported-device-IDs). The driver binds to `350b:9612`.
If the same adapter presents as `350b:f179`, configure [mode switching](INSTALL.en.md)
to leave virtual CD mode.

### Which connections have been tested?

Station mode with dual-band scans, WPA2-PSK, DHCP and Internet access has been tested
on hardware. 802.1X remains unverified. AP mode, monitor mode and Bluetooth are unsupported.
See [measured throughput and compatibility](README.en.md#project-status).

### Why is the firmware missing?

The vendor retains copyright. Obtain the files from the driver installation directory or
vendor, then [verify both hashes](firmware/README.en.md). If you have the known main
image, you can [generate its settings block](firmware/README.en.md#settings).
Without firmware you can still test module registration in QEMU.

## Installation and use

### Should I enable scan recovery if my connection drops?

Check the [timeline on the same USB port](TROUBLESHOOTING.en.md#issue1) first.
Main does not have a channel recovery option. A separate test build can compare recovery
on and off when USB stays present but beacon counters stop after scanning. This has not
been shown to fix re-enumeration or startup errors.

### Do I need to reinstall after every reboot?

No. By default run `sudo modprobe zt9612` and then insert the adapter. Automatic mode
switching and automatic module loading are independent. A previous boot-time failure
was fixed, but the full automatic boot sequence still needs testing.
[DKMS](INSTALL.en.md#dkms) can rebuild the module after a kernel upgrade.

### Can I keep Secure Boot enabled?

Yes. Sign with an enrolled key and verify the module Linux actually loads.
The installer supports [MOK enrollment](INSTALL.en.md#secure-boot).

### Can I reload the driver repeatedly?

Reboot to change modules. Repeated unloading and loading has made machines unreachable.
Avoid multiple firmware downloads during one power cycle. For handshake timeouts or a return
to virtual CD mode, see [recovery](TROUBLESHOOTING.en.md#recovery).

### Can aggregation or rate options improve speed?

Tests found no end-to-end throughput gain from firmware station sessions or A-MPDU.
Sustained UDP load may trigger firmware assertions. Keep the defaults.
See [module parameters](PARAMETERS.en.md) and [unreleased changes](CHANGELOG.en.md#unreleased).

## Development and origins

### Can I develop on Windows?

Yes. Use a Linux build environment in WSL2. The [test branch](https://github.com/Spkicn/zt9612-linux/blob/49f2a1a05532d49bcd923e1b06c6af4b127d2cc0/CONTRIBUTING.en.md#kmodlab) also provides KmodLab profiles for QEMU. A real adapter is needed to verify radio operation.

### Why an independent driver?

The project has no vendor Linux driver it can redistribute. AIC8800 devices share a
RivieraWaves message framework but differ in USB IDs, firmware containers and private
messages. The driver is maintained out of tree with no scheduled upstream inclusion.

### How can I help?

See [contributing](CONTRIBUTING.en.md). Reports from different kernels and motherboards
are useful, especially redacted logs of failures. Report security problems [privately](SECURITY.en.md).
