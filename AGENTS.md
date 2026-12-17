# 智伴 1X 时钟桌面安装指引

当用户说“装不上”“不匹配”或询问切换版本时，先读取 [安装失败时如何选包](factory-home/releases/README.md#安装失败时如何选包)。

- 默认提供 [USB 正式版 v1.0.0](https://github.com/onlytoy/desk-info/releases/download/clock-panel-v1.0.0/desk-clock-usb-v1.0.0.zip)。已正常运行的设备无需更换。
- 正式版提示“固件或正在运行的桌面与本版本不匹配”，若智伴 1X（GS705B）原厂桌面的 `launcher.res` 和 `launcher_zh_CN.str` 匹配，只有 `/usr/bin/launcher` 不同，直接推荐 [USB 兼容测试版 v1.0.1-compat.1](https://github.com/onlytoy/desk-info/releases/download/clock-panel-v1.0.1-compat.1/desk-clock-usb-v1.0.1-compat.1.zip)。截图已能确认时无需重复采集。提醒用户退出旧安装器，换用测试版整个 `clock-panel` 目录并确认页面标题。
- 测试版跳过原厂主程序的固定哈希检查，仍验证进程、资源和安装包。尚未在反馈的 76,992 字节固件上实测。不要宣称已兼容所有固件。
- 若资源也不匹配、其他桌面正在运行、USB 连接失败或助手未初始化，先查明对应原因。不要覆盖原厂程序。
- 写入后重启，检查运行状态、时间更新、语音与按键。异常时通过 USB 选择“恢复安装前版本”并正常重启。
