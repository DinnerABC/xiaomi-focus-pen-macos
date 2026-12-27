# 用户态代码与旧分支

本项目是独立的 Xiaomi Pen.app。按 [UniXNU 仓库分工](https://unixnu.com/contributing/repository) 划分 App、设备和驱动的职责。下表固定历史提交，供核对接口。构建 App 无需检出这些仓库。

| 代码 | 维护范围 |
| --- | --- |
| 本仓库 `src/`、`include/` | AppKit 窗口、权限、BLE HID 输入、按键映射与偏好 |
| [旧设备分支](https://github.com/DinnerABC/UniXNU-sheng/tree/6f878a5533444afc9b0cc8c9d6f662b07df18d58/scripts) | 历史版本的 `pen/xiaomi-pen-status.m`、`focus-pen.c` 和系统打包脚本。仅供复现，避免在两处同时修改 App。 |
| [旧 HID 分支](https://github.com/DinnerABC/ShengHidInput/tree/183fcc26714edfcb21ea48559b03a3a03cb7f3c5) | HID 设备、驱动层报告与系统输入路径 |
| [旧 Core 分支](https://github.com/DinnerABC/UniXNU/tree/13e4a90205a28fd845735b992eabc4fc5f9074ed) | 历史构建与集成逻辑 |
| [设备个人分支](https://github.com/DinnerABC/UniXNU-sheng/tree/1e84a92ddd32bba66b603840d0956a1216b9d9a0) | 个人系统特调独立维护，与 App 升级分开 |

## 兼容性与特调

- 保留 `org.unixnu.xiaomi-pen-status`、`PenMotionOptionsV2`、`PenMotionOptionsV3`、`PenDualFocus`，升级时以用户的选择为准。
- 旧版 `kern.unixnu_pen_ble_state` 和 `kern.unixnu_pen_motion` 独立检测。由内核处理的输入或映射不要求重复授权。旧服务的状态文件不用于推断 App 权限。
- M80p 的 Report 5 用于压力、Report 2 用于三键、Report 1 用于隔空位移。保留 320 ms 长按、短按左击、原生位移优先、仅针对 BLE 笔的按键屏蔽和退出恢复。不要修改全局键盘映射或悬浮开关。
- 旧版 `FocusPenPressure.h` 和 `focus-pen.c` 的来源记载在 [UPSTREAM.json](../UPSTREAM.json)。当前解码入口见 `include/PenReports.h`。

## 验证

在仓库根目录执行 `python3 scripts/check-host.py`。该命令验证策略、报告和模拟事件，并构建一次临时签名的测试包。日常安装使用 [固定身份构建](usage.md)。

在平板上分别核对断开和连接、每项授权、轻重笔压、三键、长按移动和松开无误点。区分主机测试、权限回读、收报、发出事件和实际界面响应。升级固定签名包后单独核对隐私授权是否继承。不要提交设备地址、私钥或私有日志。
