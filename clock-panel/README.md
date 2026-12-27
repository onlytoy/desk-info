# 智伴 1X 双页时钟 · USB 自动选版 v1.2.0-beta.4

适用智伴 1X（GS705B，800 × 480）。这是预发布版。下载一个整合 ZIP 即可，原厂桌面无需先装旧时钟、单独扩展或小智助手。请完整解压，不要在压缩包内运行。

![星球伙伴时钟](../factory-home/clock-faces/images/live-space.png)

本版修复接电后很久才按开机键时停留在原厂桌面的问题。旧版用户可直接选「只装或更新桌面」。

## Windows 10 / 11 x64 免配置安装

1. 将 ZIP **完整解压到新目录**，双击 `clock-panel/start.cmd`。安装页会在电脑浏览器打开，使用期间保留命令窗口。若浏览器没有自动打开，复制窗口里的本机地址。
2. 智伴开机并保持供电。用 USB 数据线只连接一台设备，等桌面和语音启动，点「检测 USB 设备」核对序列号。
3. 选「只装或更新桌面」可保留原厂语音或已部署的小智。确认使用原厂语音且想换成小智的用户，选「桌面＋小智 AI」。写入期间不要断电或拔线。
4. 提示成功后正常重启智伴，等约两分钟，重新检测 USB。首次使用小智时，让智伴连上 Wi-Fi，点「查看 AI 激活码」，登录自己的 [小智控制台](https://xiaozhi.me/) 添加设备。若绑定时等待较久，完成后再重启一次。
5. 点「检查运行状态」，确认时间更新、左右切页、语音和按键正常。使用完毕关闭命令窗口。

Windows 版内置 Python 和 ADB，电脑安装过程不需下载依赖。需要可用的 Windows USB 驱动以及智伴已开放并授权的 ADB 连接。若检测不到设备，请检查数据线、USB 驱动及授权。此包不安装系统驱动。

## 小智 AI 与恢复

- 可选安装的是小智 4.1.5 语音助手。小智会接管语音，语音对话由云端处理，需要联网和个人账号。安装包不含个人账号、激活码或配对数据。请勿分享激活码，页面会在 90 秒后隐藏它。
- 已有小智请选只装桌面。此包不更新第三方助手，也不额外部署 xwebd 管理面板或开启 Telnet。若找不到激活码，请先检查 Wi-Fi，确认已重启和助手状态。
- 如需回退，请用**本版**点「恢复安装前版本」并正常重启。会恢复首次 USB 安装前的桌面和启动方式，移除本安装器新装且校验一致的小智程序。原厂语音程序仍在。保留个人配置和配对数据，云端账号绑定请在小智平台管理。
- 本包新装的小智连续三次开机未在两分钟后确认助手运行，下一次开机会暂停新装的语音和时钟。请避免连续快速重启，触发后用本版恢复。

## 会安装哪个版本

- 原厂主程序及两份桌面资源都匹配时，采用正式版保护脚本。仅主程序不同且确认正在运行的是本机程序时，自动采用兼容测试版保护脚本。两种路径均安装四款时钟。若资源、进程或启动脚本无法识别，会停止写入。
- 保留原厂语音的设备需能确认原厂 `/usr/bin/sair` 正在运行且没有其他自定义开机入口。已部署小智的设备需完成助手初始化。不会覆盖已有助手。
- 已有受支持的 USB 旧版时钟可直接点「安装或更新」，无需先恢复。请关闭旧安装器，完整解压到新位置，切勿混用旧文件。设备空间不足时不会清理个人数据，请保留原版并检查可用空间。
- 本版桌面、手机服务已在一台运行小智助手的智伴 1X 上手动部署验证。原厂直装、兼容固件、语音部署和恢复做了模拟测试，尚未在未改装原厂机上完成实测。

## 装好以后

点时间更换首页和颜色。点天气查看三天预报，右上角可切换城市。左滑打开电台、闹钟、文件管理与设置，右滑返回。复古翻页为静态卡片样式，按分钟刷新。

在应用页顶端点「手机管理」，手机连接同一可信 Wi-Fi，打开屏幕上的地址并输入八位配对码。管理页使用局域网 HTTP，切勿转发到公网。天气、电台需联网，日常使用不需要电脑。时钟使用设备的系统时间。

[完整版本说明和截图](https://github.com/onlytoy/desk-info/blob/clock-panel-v1.2.0-beta.4/VERSION.md) · [问题反馈](https://github.com/onlytoy/desk-info/issues)

## 组件来源与构建

- [小智 4.1.5](https://github.com/moyu929/xiaozhi-zhiban/tree/20fbd97753b6803e5bbefc55a32d5fe64d1427f1/device/assistant/prebuilt) 使用上游原版 sair，许可见 `XIAOZHI-LICENSE.txt`。
- Windows 版内置 [Python 3.14.11 嵌入包](https://www.python.org/downloads/release/python-31411/) 和 [Android Platform-Tools](https://developer.android.com/tools/releases/platform-tools) 37.0.3 中的 ADB 与两个支持库。请保留 `python/LICENSE.txt` 和 `platform-tools/NOTICE.txt`。
- 从源码运行需自行准备 Python 3.8+ 和 ADB。macOS 使用 `start.command`，Linux 使用 `python3 start.py`。如需连接已有的小智控制台，运行 `python start.py --panel 路径` 指向其 panel 目录。
- 维护者可把 [Python 原包](https://www.python.org/ftp/python/3.14.11/python-3.14.11-embed-amd64.zip) 和 [Platform-Tools 原包](https://dl.google.com/android/repository/platform-tools_r37.0.3-win.zip) 放到本地 cache 目录，在仓库根目录执行 `py -3 clock-panel/build_zip.py desk-clock-usb.zip --windows cache`。构建时检查两个归档的 SHA-256。去掉 `--windows cache` 可生成不带 Windows 工具的版本。
