# 独立时钟桌面发布记录

当前部署基线为 **2026.11.29**。此版本已在智伴 1X（GS705B）实机验收。压缩包内的八个运行文件与项目安装目录、设备正在运行的桌面和设备的重启安装目录逐项一致。 [2026.11.29 安装包](desk-clock-standalone-2026.11.29.zip)

该版包括时钟颜色和天气城市选择、原厂设置和文件管理、电池和 Wi‑Fi 状态、天气备用解析、重启后恢复亮度和呼吸灯，以及键帽灯 15 秒计时。原厂屏保选择关闭时，时钟在键帽灯熄灭后继续显示。部署后用实机检查键帽灯、语音和屏幕行为。 [实机画面](../standalone-clock/device-108-key-lights-after-timeout.png) · [源码构建说明](../clock-card/BUILD.md)

## 安装失败时如何选包

1. 智伴 1X（GS705B）首次安装优先用 [USB 正式版 v1.0.0](https://github.com/onlytoy/desk-info/releases/download/clock-panel-v1.0.0/desk-clock-usb-v1.0.0.zip)。已正常运行的设备无需换包。
2. 正式版报“固件或正在运行的桌面与本版本不匹配”，先等原厂桌面和助手正常启动。只连接一台设备，在电脑上用以下只读命令核对三个文件。若已知只有第一项不同，可以直接试第 3 步。

```sh
adb -d shell md5sum /usr/bin/launcher /usr/local/resource/launcher/s800480_style_1/launcher.res /usr/local/resource/launcher/s800480_style_1/launcher_zh_CN.str
```

| 文件 | 正式版原厂 MD5 | 兼容测试版要求 |
| --- | --- | --- |
| `launcher` | `53896a492dba21bf0e6471239eb78777` | 允许不同，当前进程须与本机程序一致 |
| `launcher.res` | `a94a465260f88f822f66dacc2e83e6c2` | 须匹配 |
| `launcher_zh_CN.str` | `2c0c765b4d7d8ae1563106dce0e3cb83` | 须匹配 |

3. 只有主程序不同（例如 76,992 字节的版本），改用 [USB 兼容测试版 v1.0.1-compat.1](https://github.com/onlytoy/desk-info/releases/download/clock-panel-v1.0.1-compat.1/desk-clock-usb-v1.0.1-compat.1.zip)。退出原安装器，移走旧 `clock-panel` 文件夹，完整解压新版到控制台目录。打开新版 `start.cmd` 或 `start.command`，确认页面显示“USB 兼容测试版”，再检测 USB 并点“安装或更新”。无需修改原厂程序或手工编辑开机脚本。
4. 写入成功后正常重启，等助手空闲约两分钟，点“检查运行状态”。检查时钟是否跨分钟更新、对话及返回是否正常、机身键是否响应。若启动失败或显示异常，保持 USB 可用，在安装器中点“恢复安装前版本”，按提示正常重启。如果只出现安装前的版本拦截，尚未写入，无需恢复。

兼容测试版使用本机启动时的桌面标识来核对进程和回退目标。保留了安装包校验和原厂资源检查。只完成了模拟测试，尚未在反馈的 76,992 字节固件上验证。若资源也不同、其他桌面正在接管、USB 连接失败或助手未初始化，应先处理对应问题。请勿直接覆盖 `/usr/bin/launcher`。

## 正式版手动部署

1. 解压安装包，按其中的 `SHA256SUMS` 检查八个运行文件。压缩包的 SHA-256 为 `90965c81d674308e3bdd06c148fcf0ef5747405fb8d68bae03a7dd8797caf2c3`。
2. 将这八个文件上传到设备的暂存目录，确认 `guard`、`run-launcher`、`launcher`、`desk-info-weather` 和 `control` 有执行权限。备份现有的 `/var/upgrade/desk-clock-standalone/`，再以暂存目录整体替换它。使用设备现有的 `/var/upgrade/start_desk.sh` 启动流程。
3. 在语音空闲时正常重启设备。用 `/tmp/desk-clock-start.log` 中的启动确认检查新版已自动加载，并确认天气、语音和机身灯光。需要回退时，用部署前备份恢复安装目录后再重启。
