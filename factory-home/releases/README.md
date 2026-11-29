# 独立时钟桌面发布记录

当前部署基线为 **2026.11.29**。此版本已在智伴 1X（GS705B）实机验收。压缩包内的八个运行文件与项目安装目录、设备正在运行的桌面和设备的重启安装目录逐项一致。 [2026.11.29 安装包](desk-clock-standalone-2026.11.29.zip)

该版包括时钟颜色和天气城市选择、原厂设置和文件管理、电池和 Wi‑Fi 状态、天气备用解析、重启后恢复亮度和呼吸灯，以及键帽灯 15 秒计时。原厂屏保选择关闭时，时钟在键帽灯熄灭后继续显示。部署后用实机检查键帽灯、语音和屏幕行为。 [实机画面](../standalone-clock/device-108-key-lights-after-timeout.png) · [源码构建说明](../clock-card/BUILD.md)

## 部署

1. 解压安装包，按其中的 `SHA256SUMS` 检查八个运行文件。压缩包的 SHA-256 为 `90965c81d674308e3bdd06c148fcf0ef5747405fb8d68bae03a7dd8797caf2c3`。
2. 将这八个文件上传到设备的暂存目录，确认 `guard`、`run-launcher`、`launcher`、`desk-info-weather` 和 `control` 有执行权限。备份现有的 `/var/upgrade/desk-clock-standalone/`，再以暂存目录整体替换它。使用设备现有的 `/var/upgrade/start_desk.sh` 启动流程。
3. 在语音空闲时正常重启设备。用 `/tmp/desk-clock-start.log` 中的启动确认检查新版已自动加载，并确认天气、语音和机身灯光。需要回退时，用部署前备份恢复安装目录后再重启。
