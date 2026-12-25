# Xiaomi Focus Pen Companion for macOS (`sheng`)

Optional, standalone userspace companion app (`Xiaomi Pen.app`) for Xiaomi Pad 6S Pro (`sheng`) running macOS 27.3 on UniXNU.

## Architecture: Kernel-First, Userspace Optional

All core stylus functionality lives in **kernel space** (`UniXNU-sheng` + `ShengHidInput`, enabled by `touch-pen=1`):

- SPI THP stylus coordinates & tilt decoding (`TouchPen.h` / `TouchProbe.cpp`)
- Direct kernel BLE HID Report 5 pressure & 3-button observation (`NativeHidInput.cpp`)
- Kernel-level native key suppression for M80p side/focus keys (`HIDKeyboardModifierMappingPairs`) and kernel virtual keyboard/pointer re-emission
- Integer One Euro stabilization filter, hold-to-scroll wheel, right/middle click, and shortcut dispatch
- PMIC GLINK magnetic dock & battery snapshot (`ShengBattery.cpp` / `ShengPenState`)

**You do NOT need this app to use the Focus Pen.** Pair the pen once in macOS **System Settings → Bluetooth** and the kernel driver handles coordinates, pressure, tilt, stabilization, scroll, and button actions out of the box (configurable via `sysctl kern.unixnu_pen_motion`).

This standalone userspace repository provides **optional conveniences only** — and is never bundled into the UniXNU system image or trustcache:

- Menu bar status item & native settings window (scroll speed, stabilization, reverse scroll, A/B/Focus key mapping)
- Live pressure & button telemetry read directly from `sysctl kern.unixnu_pen_ble_state` (no root daemon, no Input Monitoring TCC permission)
- Magnetic dock capsule / Live Activity notifications from IOKit `ShengBattery` (`ShengPenState`)
- Optional automatic magnetic BLE pairing & reconnection via macOS Bluetooth services

## Kernel Interface Contract

| Interface | Access | Purpose |
| --- | --- | --- |
| IOKit `ShengBattery` → `ShengPenState` | Read-only | Magnetic dock Hall state, battery %, charging status, pen public MAC |
| `sysctl kern.unixnu_pen_ble_state` | Read-only (`uint64_t[6]`) | `[version=1, attached_devices, fresh_pressure, buttons_mask, report_count, last_report_ms]` |
| `sysctl kern.unixnu_pen_motion` | Read/Write (`uint32_t`) | Packed V2/V3 motion & key mode preference (`include/PenMotionSettings.h`) |

## Build & Install

No root daemon is built or required.

```sh
# Build Xiaomi Pen.app into ./dist/Xiaomi Pen.app
python3 scripts/build.py

# Build and install into /Applications/Xiaomi Pen.app + ~/Library/LaunchAgents
python3 scripts/build.py --install

# Uninstall
python3 scripts/build.py --uninstall

# Run host unit tests and build verification
python3 scripts/check-host.py
```

If building on a Mac for a target requiring `arm64e`, pass `--target arm64e-apple-macos27.0`.

## Licenses & Provenance

See [UPSTREAM.json](UPSTREAM.json) and [licenses/](licenses/) (`GPL-2.0` / `Apache-2.0`).
