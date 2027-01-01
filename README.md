# desk-info — 横屏信息台

智伴教育机器人 1X（GS705B）的**独立桌面信息台**程序，直接绘制 `/dev/fb0` 帧缓冲，
支持原厂语音环境和已部署小智助手的设备。天气无需第三方 API Key。

## Windows 双击安装时钟和可选的小智 AI

**[下载 Windows 10 / 11 x64 免配置版 v1.2.0-beta.5.4](https://github.com/onlytoy/desk-info/releases/download/clock-panel-v1.2.0-beta.5.4/desk-clock-usb-windows-x64-v1.2.0-beta.5.4.zip)** · [版本说明和截图](VERSION.md) · [安装与恢复](clock-panel/README.md)

**新增 USB 兼容性检测。** 使用 1.0 等旧系统的用户可以先检测，再决定是否安装。需要反馈时，点「导出检测报告 (.txt)」，把 TXT 文件发给维护者即可。检测不会自动安装或上传。[查看检测步骤与结果说明](VERSION.md#旧系统先检测再决定是否安装)

这个预发布版内置 Python 和 ADB。匹配的原厂桌面可直装，已有 USB 时钟可更新。包含四款时钟、七种颜色、三天预报、全国 519 个天气地点、三页桌面、网络电台、播客、音乐和最多 10 条独立闹钟。手机可管理闹钟、天气和桌面，或[绑定自己的 NAS 音乐库](docs/nas-music.md)。

![三页桌面应用入口](docs/images/nas-apps.png)

1. 将 ZIP **完整解压到新目录**，双击 `clock-panel/start.cmd`。安装页会在电脑浏览器打开，使用期间保留命令窗口。若浏览器没有自动打开，复制窗口里的本机地址。
2. 智伴开机并保持供电。用 USB 数据线只连接一台设备，等桌面和语音启动，可选填系统版本，点「兼容性检测」。核对设备和两种安装方式的结果。
3. 若只做检测，可在此结束。要安装时，选「只装或更新桌面」可保留原厂语音或已部署的小智。确认使用原厂语音且想换成小智的用户，选「桌面＋小智 AI」。写入期间不要断电或拔线。
4. 提示成功后，若有可移动磁盘请先安全弹出。**拔下电脑数据线再正常重启**，等约两分钟，看到时钟后再接线，点「兼容性检测」重新识别设备。若停在 USB 传输页，安全弹出并拔线后会自动继续启动。首次使用小智时，让智伴连上 Wi-Fi，点「查看 AI 激活码」，登录自己的 [小智控制台](https://xiaozhi.me/) 添加设备。若绑定时等待较久，完成后再重启一次。
5. 点「检查运行状态」，确认时间更新、左右切页、语音和按键正常。使用完毕关闭命令窗口。

需具备可用的 USB 驱动和 ADB 连接。可选小智 4.0.7-desk5 支持电台、天气、播客和闹钟的 MCP 联动。只更新桌面会保留已有助手。新装小智会接管原厂语音，对话由云端处理。遇到异常时请使用本版「恢复安装前版本」并正常重启。macOS 和 Linux 用户可用 [beta.2 桌面版](https://github.com/onlytoy/desk-info/releases/tag/clock-panel-v1.2.0-beta.2)，需自备 Python 和 ADB。

**验证范围**　已在一台装有小智助手的设备上实测从手动版经 USB 升级、重启、保留配对和个人设置。整合包的原厂直装、语音部署及恢复流程目前通过模拟测试，尚待未改装设备实测。固件仅主程序不同时会选择兼容测试版保护脚本，可能出现显示异常。详见[选版和故障排查](factory-home/releases/README.md#安装失败时如何选包)。

[查看手机管理和音乐播放器截图](docs/nas-music.md)

已有小智助手、希望继续使用经典时钟的用户可下载 [USB 稳定版 v1.1.0](https://github.com/onlytoy/desk-info/releases/download/clock-panel-v1.1.0/desk-clock-usb-v1.1.0.zip)。已正常运行的设备无需更换。[小智控制台与 USB 准备说明](https://github.com/moyu929/xiaozhi-zhiban#readme)

## 独立时钟桌面的部署基线

旧版单页时钟的部署基线为 2026.11.29。[基础时钟发布记录](factory-home/releases/README.md) · [时钟桌面版本记录](VERSION.md)

## 目标设备

| 项 | 规格 |
|----|------|
| SoC | ACTIONS OWL（ARM Cortex-A5） |
| 系统 | Linux 3.10.52 + uClibc + BusyBox |
| 屏幕 | `/dev/fb0`，480×1600 虚拟（2 帧 480×800），16bpp RGB565，物理横屏 800×480 |
| 可写区 | `/var/upgrade`（vfat，9.8MB） |

## 编译

需要 ARM soft-float uClibc 交叉工具链（Linux 环境 / WSL / CI）：

```bash
# 工具链放本仓库 toolchain/ 目录
bash build.sh          # 产物 build/desk-info
```

## 帧缓冲版部署

1. 把 `desk-info` 推到设备 `/var/upgrade/`（例如通过 xwebd 上传）。
2. 保持 `launcher` 和小智助手运行。若面板启用了小智助手的独立待机表情，
   关闭该选项，避免它和时钟同时绘制空闲画面。
3. 启动 `/var/upgrade/desk-info`。小智助手进入 Idle、背光开启且原厂画面稳定后，时钟显示。
   若原厂表情仍在播放，时钟会等待，避免两边轮流覆盖画面。
   唤醒后由原厂界面绘制对话动画。机身按键和息屏继续由原厂界面和助手处理。

## 路线图

- [x] V1：直接绘制帧缓冲的大时钟 + 日期（验证通路）
- [ ] V2：天气（Open-Meteo）+ 左右分栏信息布局
- [ ] V3：日历/倒数日/行情滚动/新闻等

## 与 zhiban 的区别

zhiban 是替换原厂 `sair` 语音助手（依赖原厂后台激活/OTA/ASR/LLM）；
本项目是独立进程，通过助手的本地状态文件判断何时可绘制帧缓冲，天气数据来自 Open-Meteo。
