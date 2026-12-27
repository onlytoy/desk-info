# 独立时钟桌面发布记录

## v1.2.0-beta.4 · 接电后延迟开机修复

[下载 Windows x64 安装包](https://github.com/onlytoy/desk-info/releases/download/clock-panel-v1.2.0-beta.4/desk-clock-usb-windows-x64-v1.2.0-beta.4.zip) · [版本记录](../../VERSION.md)

插电后可以稍晚再按开机键。原厂语音和小智都支持延迟开机。安装过 beta.3 的用户选「只装或更新桌面」，无需重装语音。

## v1.2.0-beta.3 · Windows 免配置版

[下载 Windows x64 整合包](https://github.com/onlytoy/desk-info/releases/download/clock-panel-v1.2.0-beta.3/desk-clock-usb-windows-x64-v1.2.0-beta.3.zip) · [版本记录](../../VERSION.md) · [安装和恢复](../../clock-panel/README.md)

完整解压，双击 `clock-panel/start.cmd`。内置 Python 和 ADB，需可用的 USB 驱动。默认只更新桌面，原厂语音设备可选装小智 4.1.5。随包的 `xiaozhi-voice-4.1.5.zip` 仅供安装器读取，包含[上游助手程序](https://github.com/moyu929/xiaozhi-zhiban/tree/20fbd97753b6803e5bbefc55a32d5fe64d1427f1)和 MIT 许可。首次使用需联网绑定个人账号。语音部署和恢复经过模拟测试，尚待原厂机实测。

## v1.2.0-beta.2 · 双页时钟 USB 一体包

[下载整合包](https://github.com/onlytoy/desk-info/releases/download/clock-panel-v1.2.0-beta.2/desk-clock-usb-v1.2.0-beta.2.zip) · [版本介绍和实机截图](../../VERSION.md) · [安装说明](../../clock-panel/README.md)

本次预发布将四款首页、全国天气和三天预报、网络电台、闹钟与手机管理打进同一个 USB 安装包。可直接从匹配的原厂桌面安装，或更新已由 USB 安装器接管的时钟。保留原有语音环境。新桌面功能经过手动部署实测，USB 整合安装和原厂语音路径只做过模拟测试。

## 经典单页时钟

原部署基线为 **2026.11.29**。此版本已在智伴 1X（GS705B）实机验收。压缩包内的八个运行文件与项目安装目录、设备正在运行的桌面和设备的重启安装目录逐项一致。 [2026.11.29 安装包](desk-clock-standalone-2026.11.29.zip)

该版包括时钟颜色和天气城市选择、原厂设置和文件管理、电池和 Wi‑Fi 状态、天气备用解析、重启后恢复亮度和呼吸灯，以及键帽灯 15 秒计时。原厂屏保选择关闭时，时钟在键帽灯熄灭后继续显示。部署后用实机检查键帽灯、语音和屏幕行为。 [实机画面](../standalone-clock/device-108-key-lights-after-timeout.png) · [源码构建说明](../clock-card/BUILD.md)

## 安装失败时如何选包

**使用四款首页或原厂语音**　请选择 [v1.2.0-beta.2 一体包](https://github.com/onlytoy/desk-info/releases/download/clock-panel-v1.2.0-beta.2/desk-clock-usb-v1.2.0-beta.2.zip)，解压到新目录。无需先安装单页时钟或单独执行旧扩展脚本。原厂语音设备需有可用 ADB，识别到原厂语音及管理进程，且无其他开机脚本。已安装小智的设备需完成助手部署。两者都要核对固件并检查可写空间。

**继续使用经典版且已装小智**　使用 [USB 自动选版安装包 v1.1.0](https://github.com/onlytoy/desk-info/releases/download/clock-panel-v1.1.0/desk-clock-usb-v1.1.0.zip)。退出旧安装器，移走旧的 `clock-panel` 文件夹，再完整解压新版。打开安装器后确认页面显示「USB 自动选版 v1.1.0」。检测 USB 设备、核对序列号，点一次「安装或更新」即可。无需手动切换或再次下载。

| 检测结果 | 安装器行为 |
| --- | --- |
| 原厂主程序与两份资源都匹配 | 安装正式版 |
| 两份资源匹配，本机运行程序与磁盘文件一致，只有原厂主程序哈希不同 | 自动安装兼容测试版 |
| 已有时钟正常运行且能识别启动脚本 | 沿用正在运行的版本，避免误读挂载后的桌面 |
| 原厂资源不同、其他桌面接管、读取失败或版本无法识别 | 停止安装，检查当前桌面和报错 |

同一安装包的两种保护路径共用时钟、天气和其他运行文件，仅启动脚本 `guard` 不同。安装结果会显示所选版本。正式版保留固定哈希检查，兼容测试版按本机启动时的原桌面核对进程和回退目标。兼容路径已做模拟测试，尚未在反馈的 76,992 字节固件上实测。

**安装后检查**。写入成功后正常重启，等助手空闲约两分钟，点「检查运行状态」。检查时钟是否跨分钟更新、语音唤醒后能否对话并返回、机身键是否响应。若显示或启动异常，通过 USB 点「恢复安装前版本」并正常重启。若在写入前就被拦截，无需恢复。

**排查旧版报错**。旧版提示“固件或正在运行的桌面与本版本不匹配”时，先用整合包重试。若仍无法安装，确认已装小智的设备已完成初始化，或原厂语音环境可用，且仅连接一台 USB 设备。需要核对原厂文件时，在原厂桌面运行期间用以下只读命令检查。时钟运行时会挂载自己的文件，此时输出不能代表原厂版本。

```sh
adb -d shell md5sum /usr/bin/launcher /usr/local/resource/launcher/s800480_style_1/launcher.res /usr/local/resource/launcher/s800480_style_1/launcher_zh_CN.str
```

| 文件 | 正式版原厂 MD5 | 兼容测试版要求 |
| --- | --- | --- |
| `launcher` | `53896a492dba21bf0e6471239eb78777` | 允许不同，当前进程须与本机程序一致 |
| `launcher.res` | `a94a465260f88f822f66dacc2e83e6c2` | 须匹配 |
| `launcher_zh_CN.str` | `2c0c765b4d7d8ae1563106dce0e3cb83` | 须匹配 |

请勿直接覆盖 `/usr/bin/launcher`。

## 正式版手动部署

1. 解压安装包，按其中的 `SHA256SUMS` 检查八个运行文件。压缩包的 SHA-256 为 `90965c81d674308e3bdd06c148fcf0ef5747405fb8d68bae03a7dd8797caf2c3`。
2. 将这八个文件上传到设备的暂存目录，确认 `guard`、`run-launcher`、`launcher`、`desk-info-weather` 和 `control` 有执行权限。备份现有的 `/var/upgrade/desk-clock-standalone/`，再以暂存目录整体替换它。使用设备现有的 `/var/upgrade/start_desk.sh` 启动流程。
3. 在语音空闲时正常重启设备。用 `/tmp/desk-clock-start.log` 中的启动确认检查新版已自动加载，并确认天气、语音和机身灯光。需要回退时，用部署前备份恢复安装目录后再重启。
