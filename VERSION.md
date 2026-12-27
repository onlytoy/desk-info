# 智伴 1X 时钟桌面版本记录

## v1.2.0-beta.4 · 修复接电后延迟开机

**[下载 Windows x64 免配置版](https://github.com/onlytoy/desk-info/releases/download/clock-panel-v1.2.0-beta.4/desk-clock-usb-windows-x64-v1.2.0-beta.4.zip)** · [SHA-256](https://github.com/onlytoy/desk-info/releases/download/clock-panel-v1.2.0-beta.4/desk-clock-usb-windows-x64-v1.2.0-beta.4.zip.sha256) · [安装与恢复](clock-panel/README.md)

- 设备接电后可能只进入充电状态。旧版本在电源键按下前就可能用完两分钟等待时间。现在后台会等待实际开机和语音就绪，再切换桌面。启动后的校验和异常回退继续生效。
- 本包安装的小智会在系统桌面进程出现后才开始统计短时间重启次数。升级旧保护脚本时清除旧计数。
- 已装 beta.3 的用户完整解压到新目录，双击 `clock-panel/start.cmd`，选「只装或更新桌面」。无需重装或重新绑定小智。
- 本版沿用小智 4.1.5 和四款时钟。智伴 1X 手动部署版已实测重启。USB 包对原厂语音和小智模拟了延迟一小时开机。

## v1.2.0-beta.3 · Windows 免配置安装和可选小智 AI

**[下载 desk-clock-usb-windows-x64-v1.2.0-beta.3.zip](https://github.com/onlytoy/desk-info/releases/download/clock-panel-v1.2.0-beta.3/desk-clock-usb-windows-x64-v1.2.0-beta.3.zip)** · [SHA-256](https://github.com/onlytoy/desk-info/releases/download/clock-panel-v1.2.0-beta.3/desk-clock-usb-windows-x64-v1.2.0-beta.3.zip.sha256) · [安装与恢复](clock-panel/README.md)

适用智伴 1X（GS705B，800 × 480）。此预发布版沿用 beta.2 的双页桌面和手机管理，内置 Python 3.14.11 和 ADB 37.0.3。Windows 10 / 11 x64 用户完整解压后双击 `clock-panel/start.cmd`，无需安装 Python 或配置 PATH。请确保 USB 驱动及 ADB 连接可用。

| 设备现状 | 选择 | 结果 |
| --- | --- | --- |
| 想保留原厂语音 | 只装或更新桌面 | 装四款时钟，保留原厂语音 |
| 已有小智 | 只装或更新桌面 | 保留助手和个人配置 |
| 原厂语音，想用小智 | 桌面＋小智 AI | 加装小智 4.1.5，重启后绑定个人账号 |

**首次使用 AI**　智伴连上 Wi-Fi，重启后重新检测 USB，点「查看 AI 激活码」，在 [小智控制台](https://xiaozhi.me/) 添加设备。语音对话由云端处理，请勿公开激活码。包内没有个人账号和配对信息。

**恢复**　使用本版恢复首次 USB 安装前的桌面，同时移除由本包新装且校验一致的助手程序。保留个人配置。连续三次未通过开机检查时，下次开机会暂停本包新装的语音和桌面。

**测试范围**　已在 Windows 隔离路径验证随包启动、ADB 版本和校验流程。模拟测试覆盖原厂直装、升级、语音保护和恢复。尚未在未改装原厂机完成整套安装、绑定及对话实测。

![Windows 免配置安装器](docs/images/clock-usb-ai.png)

## v1.2.0-beta.2 · USB 一体安装包

**[下载 desk-clock-usb-v1.2.0-beta.2.zip](https://github.com/onlytoy/desk-info/releases/download/clock-panel-v1.2.0-beta.2/desk-clock-usb-v1.2.0-beta.2.zip)**　[校验文件](https://github.com/onlytoy/desk-info/releases/download/clock-panel-v1.2.0-beta.2/desk-clock-usb-v1.2.0-beta.2.zip.sha256) · [GitHub 发布页](https://github.com/onlytoy/desk-info/releases/tag/clock-panel-v1.2.0-beta.2) · [安装和恢复说明](https://github.com/onlytoy/desk-info/blob/clock-panel-v1.2.0-beta.2/clock-panel/README.md)

这是面向智伴 1X（GS705B，800 × 480）的预发布版。原厂桌面可以直接装，原来使用 USB 安装器的用户也可以直接升级。整合包已经包含新版桌面和手机服务，无需先装 v1.1.0 或单独下载 beta.1 扩展。

![双页时钟桌面的 USB 安装页](docs/images/clock-usb-faces.png)

### 装好以后怎么玩

| 星球伙伴 | 山湖晨光 |
| --- | --- |
| ![星球伙伴](factory-home/clock-faces/images/live-space.png) | ![山湖晨光](factory-home/clock-faces/images/live-lake.png) |
| **复古翻页** | **极简大字** |
| ![复古翻页](factory-home/clock-faces/images/live-flip.png) | ![极简大字](factory-home/clock-faces/images/live-basic.png) |

- **点时间**　切换以上四款首页和七种数字颜色。前三款带离线农历（2020 至 2049 年）。翻页款按分钟更新数字，无翻动动画。
- **点天气**　查看今明后三天的天气、最高最低温和最高降水概率。右上角「切换城市」可选 [519 个地点](factory-home/clock-faces/城市清单.md)。天气由 Open-Meteo 提供。
- **左滑**　进入网络电台、闹钟、文件管理和设置。四个内置台，另支持 16 个自定义电台。每日闹钟支持稍后五分钟再响。
- **手机管理**　点应用页顶部按钮，手机连接同一可信 Wi-Fi 后，用浏览器打开屏幕显示的地址并输入八位配对码。可以换首页、颜色和城市，添加电台和设置闹钟。服务运行在智伴上，电脑可以关机。管理页使用局域网 HTTP，请勿映射到公网。

| 直接在屏幕选风格 | 三天预报 |
| --- | --- |
| ![风格选择](factory-home/clock-faces/images/live-picker.png) | ![天气预报](factory-home/clock-faces/images/live-forecast.png) |

### 安装、升级和恢复

1. 电脑需要 Python 3.8+ 和 ADB，完整解压整合 ZIP。若有旧安装器，先关闭并解压到新位置。不要将新版文件逐个混入旧目录。
2. 用数据线只接一台智伴，保持供电，等原厂语音或小智正常启动。Windows 双击 `clock-panel/start.cmd`，macOS 双击 `start.command`，Linux 在该目录执行 `python3 start.py`。若在小智控制台内启动，点「时钟桌面」。
3. 点「检测 USB 设备」，核对序列号，点「安装或更新」。成功后正常重启，等待约两分钟，再次检测并点「检查运行状态」。检查时间跨分钟更新、语音、机身键、天气与手机管理。
4. 如遇异常，连接 USB 选择「恢复安装前版本」，完成后正常重启。首次安装记录在升级时保留，恢复回到首次使用 USB 安装器之前的桌面。用户设置单独保留。

### 自动选版和适用范围

| 设备情况 | 处理方式 |
| --- | --- |
| 未装小智的原厂桌面 | 需有可用 ADB、运行中的原厂语音和系统管理进程，且没有其他启动脚本。创建独立开机入口，不替换语音程序。 |
| 装了小智，仍是原厂桌面 | 验证助手和开机环境，沿用原助手，在助手空闲后启动时钟。 |
| 已装受支持的 USB 时钟 | 识别原有保护脚本并保留首次备份，直接更新。需要足够空间暂存新版。 |
| 原厂主程序和两份资源均匹配 | 使用正式版保护脚本。 |
| 仅原厂主程序不同 | 两份资源和本机运行进程核验通过后采用兼容测试版保护脚本。 |
| 资源不匹配、助手安装不完整、无法识别的自定义桌面或空间不足 | 停止安装，保留当前桌面。请按具体报错处理，不要跳过校验。 |

两种保护脚本均随本次预发布版安装同一套新桌面。原厂 launcher 和资源不做永久覆盖。开启 USB 调试、连接驱动和底层固件升级不在本包功能内。原厂语音取决于原有服务，保留语音程序不代表能恢复停运的云服务。

**验证范围**　四款首页、天气、电台、闹钟设置、手机管理及重启保留已在一台装有小智助手 4.0.7 的智伴 1X 上手动部署验证。本次 USB 整合流程采用模拟文件系统和模拟 ADB 测试。未改装原厂机和不同固件的 USB 直装、回退仍待实机验证。稳定版用户无需为了本次预发布升级。

SHA-256

```text
7eeffc5a94a4b5d27a23f0498759a33e23204acb0ced9856e86474f680ea17ef  desk-clock-usb-v1.2.0-beta.2.zip
```

## 之前的版本

- [v1.2.0-beta.1](https://github.com/onlytoy/desk-info/releases/tag/clock-faces-v1.2.0-beta.1) 为 v1.1.0 正式版时钟提供单独扩展，需要分步安装。
- [v1.1.0](https://github.com/onlytoy/desk-info/releases/tag/clock-panel-v1.1.0) 为已有小智助手的设备提供 USB 自动选版，保留稳定版下载。
- [2026.11.29 基础时钟及校验说明](factory-home/releases/README.md) 提供早期部署文件与已验证的原厂资源信息。
