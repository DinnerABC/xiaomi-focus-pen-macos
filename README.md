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
2. 在平板的蓝牙设置里连接手写笔，打开 Xiaomi Pen。按提示允许蓝牙，在“权限设置”点击各行的“前往开启”。返回后点“重新检查权限”，必要时应用会重开一次。“开始使用”返回设备页，不会代替系统授权。
3. 保持菜单栏应用运行。默认侧键 A 按住移动滚动，侧键 B 向上翻页。焦点键短按左击，按住 320 毫秒进入隔空移动。已有用户设置优先。需要登录自动启动时，可在系统登录项添加 App，已有启动项的设备无需重复添加。
4. 后续更新先运行 `git pull --ff-only`，再使用同一台 Mac 和同一签名重新构建。将新版 App 和 `scripts/update-tablet.sh` 传到平板的临时目录，参照[更新说明](docs/usage.md#keeping-permissions-across-updates)操作。升级脚本要求已有安装，首次安装直接复制即可。

## 权限设置

| 权限 | 作用 |
| --- | --- |
| 蓝牙 | 发现并连接触控笔。授权状态与当前是否连接分开显示。 |
| 输入监控 | 读取触控笔的压力和按键报告。 |
| 设备控制和数据访问 | 发送鼠标点击及快捷键。光标能移动也可能缺少这项权限。 |

绿色表示已允许，橙色表示需要处理，灰色表示当前内核已接管相应功能。拒绝某项后仍可使用其余功能。

## Documentation

- [Build, permissions and upgrades](docs/usage.md) · English setup instructions
- [代码归属、历史版本与验证](docs/maintenance.md) · Driver boundaries and preserved tuning
- [Upstream sources](UPSTREAM.json) · [License texts](licenses/)

This independent companion is distributed as source only. Build and sign it on your own Mac.
