# Xiaomi Focus Pen Companion for macOS (`sheng`)

Optional, standalone userspace companion app (`Xiaomi Pen.app`) for Xiaomi Pad 6S Pro (`sheng`) running macOS 27.3 on UniXNU.

## 中文快速开始

本仓库仅提供源码，不发布预编译 App。适用于已经在小米平板 6S Pro（sheng）上运行 UniXNU macOS 27.3 的用户。需要系统已支持手写笔和蓝牙 HID。App 负责显示压感、映射按键和显示磁吸状态，坐标、书写和绘图软件的压感由系统驱动处理。M80p 已有实机输入记录，P81c 仅验证了解码逻辑。

### 在开发用 Mac 上构建

准备 Git、Python 3.9 或更高版本，以及能通过 `xcrun` 使用的 Clang 和 macOS 27 SDK。Live Activity 需要相应的 Swift 工具链和 27.3 或更新的 SDK，遇到扩展编译问题可追加 `--live-activity off`。

```sh
git clone https://github.com/DinnerABC/xiaomi-focus-pen-macos.git
cd xiaomi-focus-pen-macos
python3 scripts/setup-signing.py
python3 scripts/build.py --target arm64e-apple-macos27.0
```

第一次运行 `setup-signing.py` 会在你自己的 Mac 登录钥匙串创建不可导出的本地签名身份。以后只需执行构建命令。保留原钥匙串和本机签名配置，勿上传私钥。换电脑、换证书或从旧版临时签名迁移可能需要重新授权。跨版本签名要求已验证，实际权限继承取决于目标系统。

### 在平板上使用

1. 将生成的 `dist/Xiaomi Pen.app` 整包复制到平板的“应用程序”。在开发用 Mac 上加 `--install` 会安装到这台 Mac，不能远程安装到平板。
2. 在平板的蓝牙设置里连接手写笔，打开 Xiaomi Pen。按提示允许蓝牙，在“操作与按键”里依次开启“输入监控”和“设备控制和数据访问”。若授权后状态未刷新，点“重新载入权限”。
3. 保持菜单栏应用运行。默认侧键 A 按住移动滚动，侧键 B 向上翻页。焦点键短按左击，按住 320 毫秒进入隔空移动。已有用户设置优先。需要登录自动启动时，可在系统登录项添加 App，已有启动项的设备无需重复添加。
4. 后续更新先运行 `git pull --ff-only`，再使用同一台 Mac 和同一签名重新构建。将新版 App 和 `scripts/update-tablet.sh` 传到平板的临时目录，参照下方升级说明操作。升级脚本要求已有安装，首次安装直接复制即可。

## Focus Pen input

The sheng driver owns stylus coordinates, digitizer pressure, tilt and filtering.
The companion displays pressure and remaps keys while it runs in menu mode.
It does not inject a second pen stream or change drawing-app pressure curves.

On the current sheng tree the app opens a shared IOHIDManager for Xiaomi VID
0x0022 and PID 0x4d80 or 0x4d81. Report 5 supplies little-endian pressure
(M80p 4095, P81c 16383 full scale). The panel refreshes at 30 Hz and clears
pressure after 500 ms without a sample. Report 2 supplies Page Down, Page Up
and F19. The first reporting pen owns the session until removal.

In the settings window, grant Input Monitoring for HID access and Accessibility
for synthetic shortcuts and mouse events if requested, then quit and reopen.
Keep the menu app running. A, B and Focus default to hold-to-scroll, Page Up
and dual focus on the current standalone path. The new Focus menu setting
defaults to left-click on release before 320 ms, then air movement on hold.
Choose a different Focus action to disable it. The old V2/V3 mapping stays
available independently. M80p Report 1 provides signed X/Y if emitted.
The app defers to observed native cursor movement and otherwise posts relative
motion. It never enables kernel hover. Physical off-screen support depends
on the pen sending movement reports. Each menu offers
13 actions, including disabled, original key, right/middle hold, screenshot,
undo/redo, copy/paste and E/B. Letter shortcuts use US physical key positions.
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

The tablet updater does not register a second LaunchAgent. Leave the existing
system agent in place. On the first launch use the controls tab to open each
missing privacy setting. Returning to the app after an explicit permission
request may relaunch it once to clear stale preflight results. Use the reload
button if you granted access outside the app. Only macOS can grant consent.

## Licenses & Provenance

See [UPSTREAM.json](UPSTREAM.json) and [licenses/](licenses/) (`GPL-2.0` / `Apache-2.0`).
