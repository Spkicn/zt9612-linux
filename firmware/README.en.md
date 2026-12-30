# Firmware for ZT9612U

[简体中文](README.md) · **English**

ZTOP owns the firmware and settings. The project has no redistribution license.
Obtain the files separately. The [driver](../driver/zt9612.c) uses `request_firmware()`
to load both files directly from `/lib/firmware/`.

## Required files

| Filename | Bytes | SHA-256 |
|---|---:|---|
| `zt9612_fw.bin` | 219,076 | `8562003c3558c7f608d5ff926d368d6de021c1ae12ac833978ea7c4e5a9ebe2d` |
| `zt9612_settings.bin` | 212 | `58c2d73a4d2a1c1eb10a606a6e0bf6a201fb8f288fce1cbe0ce5364f7271fb46` |

The main image starts with `"ZT"` followed by the 16-bit ID `0x9612`.
A different model's image, such as `zt9611_fw.bin`, is incompatible.

## Where to look

- The virtual CD (`350b:f179`, “Wi-Fi6 Adapter”) contains the Windows installer.
  Look in its installation or extraction directory. Some CAB archives
  contain just the main image and `rwnx_settings.ini`.
- Ask the module vendor for the ZT9612U V1.0 / ACEV100 package.
  The Linux/Android package `ZTOP_ACEV100_Android_wifi_bt_*.tar.gz` includes `fw/zt9612_fw.bin`.
- The seller may be able to put you in touch with vendor support.

<a id="settings"></a>

## Prepare settings from a known main image

A contributor to [Issue #1](https://github.com/Spkicn/zt9612-linux/issues/1) identified
the known settings as `0x01` followed by 211 zero bytes. This matches the reference file
byte for byte. Put the main image in a writable directory and run the command from the
repository root. On Windows, use `python` if appropriate.

```bash
python3 scripts/prepare-settings.py /path/to/firmware-dir
```

The script checks the main image size and hash first. It creates the settings file in the
same directory or verifies an existing file without overwriting it. This applies only to the
listed build. It does not convert arbitrary INI files, access the adapter or require root.

## Install

```bash
sudo ./scripts/install-firmware.sh /path/to/firmware-dir
# Alternatively, specify both files
sudo ./scripts/install-firmware.sh ~/zt9612_fw.bin ~/zt9612_settings.bin
```

The installer checks both hashes. The driver writes the settings block at `0x210CE700`
with XOR16 `0x0001`. If the block is missing, the driver logs `no settings firmware, skipping`
and continues. Use both files for testing. A missing block has not been established as the
cause of USB disconnects.

## Redistribution

Keep binaries out of Git. If redistribution rights are granted, follow the
[linux-firmware WHENCE convention](https://git.kernel.org/pub/scm/linux/kernel/git/firmware/linux-firmware.git).
Document filenames, versions, product, licensor, terms in `LICENSE.<vendor>`,
redistribution rights and any patent grant.
