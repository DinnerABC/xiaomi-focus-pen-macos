# Xiaomi Pen · Setup and controls

On the build Mac, clone this repository and work from its root. Install Git,
Python 3.9+ and Apple command line tools with a macOS 27 SDK. Build for a
sheng tablet running UniXNU macOS 27.3 with pen and Bluetooth support.

```sh
python3 scripts/setup-signing.py
python3 scripts/build.py --target arm64e-apple-macos27.0
```

Copy the full signed `dist/Xiaomi Pen.app` to the tablet’s Applications folder
and pair in Bluetooth settings. The optional Live Activity needs the macOS
27.3 SDK and Swift. Pass `--live-activity off` to omit the extension.
The install switch acts on the computer that runs the command.

## Focus Pen input

The sheng driver owns stylus coordinates, digitizer pressure, tilt and filtering.
The companion displays pressure and remaps keys while it runs in menu mode.
It does not inject a second pen stream or change drawing-app pressure curves.

On the current sheng tree the app opens a shared IOHIDManager for Xiaomi VID
0x0022 and PID 0x4d80 or 0x4d81. Report 5 supplies little-endian pressure
(M80p 4095, P81c 16383 full scale). The panel refreshes at 30 Hz and clears
pressure after 500 ms without a sample. Report 2 supplies Page Down, Page Up
and F19. The first reporting pen owns the session until removal.

Open **权限设置** (Permissions). Each orange row opens the matching macOS
privacy pane. Grant Bluetooth for discovery, Input Monitoring for HID access
and Accessibility for mouse clicks and shortcuts. **重新检查权限** checks
again and can reopen the app once. **开始使用** returns to the device tab
even with partial access. The connection indicator is independent of consent.
Keep the menu app running. A, B and Focus default to hold-to-scroll, Page Up
and dual focus on the current standalone path. The new Focus menu setting
defaults to left-click on release before 320 ms, then air movement on hold.
Choose a different Focus action to disable it. The old V2/V3 mapping stays
available independently. M80p Report 1 provides signed X/Y if emitted.
The app defers to observed native cursor movement and otherwise posts relative
motion. It never enables kernel hover. Physical off-screen support depends
on the pen sending movement reports. Each menu offers
15 actions in standalone mode, including disabled, original key, right/middle
hold, screenshot, undo/redo, copy/paste, E/B, and scroll wheel up/down (tap or
hold to repeat, respecting the scroll direction switch). Letter shortcuts use US physical key positions.
A mapping change applies on the next press. Shared mouse holds release on
the last key up, device removal or normal quit.

Scrolling follows vertical cursor movement during recent pen reports.
It does not suppress native tip dragging or enable hover. The app suppresses remapped keys on the M80p BLE service using UserKeyMapping
and restores its saved map on exit if no one else has changed it. Native keys
pass through without a second synthetic keystroke.
Verify on hardware with a light-to-heavy stroke, lift, each key and a disconnect
during a hold. Confirm drawing-app response separately from the panel.

## Optional kernel interfaces

The app uses ShengBattery → ShengPenState for magnetic dock and battery status.
If available, kern.unixnu_pen_ble_state supplies telemetry. A kernel with
kern.unixnu_pen_motion retains key ownership to avoid duplicate events.
These two sysctls are absent from the active sheng charge-budget tree.

## Build & Install

No root daemon is built or required. Standalone signatures use only the public
Bluetooth entitlement. Pair in System Settings if private pairing services
are unavailable. For a three-minute input check, launch the app once with
`--input-test` while no other instance is running. The diagnostic prints
HID open state, permission preflights, cumulative pressure sample count,
peak pressure, key down/up masks (A=1, B=2, Focus=4) and posted event count
to stderr. Posting does not prove that another app acted on the event.

```sh
# Once on the signing Mac, if no identity is configured
python3 scripts/setup-signing.py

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

## Keeping permissions across updates

The setup script creates a non-exportable local code signing identity in
the Mac login keychain. The public fingerprint is pinned in
`~/Library/Application Support/Xiaomi Pen/signing.sha1`. Keep the original
signing Mac and keychain. A lost key or new certificate may require fresh
consent. The script does not install a trusted root or edit privacy databases.
Use `--sign -` only for disposable builds. Do not deploy them over a working app.

Use `--check-against "/path/to/previous/Xiaomi Pen.app"` to verify both
designated requirements. The first migration from a CDHash-only signature
requires fresh confirmation if macOS asks. On the tablet, stage a verified
copy outside /Applications and run the following as the desktop user:

```sh
bash scripts/update-tablet.sh "/path/to/staged/Xiaomi Pen.app" --check
# Only for the first move from ad-hoc, after checking the certificate pin
bash scripts/update-tablet.sh "/path/to/staged/Xiaomi Pen.app" --migrate
# Subsequent updates with the same signing identity
bash scripts/update-tablet.sh "/path/to/staged/Xiaomi Pen.app" --update
```

Run the script as the desktop user. A root-owned installation can require
administrator confirmation for the file swap. The app opens as the desktop
user. The tablet updater does not register a second LaunchAgent. Leave the existing
system agent in place. On the first launch use the Permissions tab to open each
missing privacy setting. Returning to the app after an explicit permission
request may relaunch it once to clear stale preflight results. Use the recheck
button if you granted access outside the app. Only macOS can grant consent.

## Licenses & Provenance

See [UPSTREAM.json](../UPSTREAM.json) and [licenses/](../licenses/) (`GPL-2.0` / `Apache-2.0`).
