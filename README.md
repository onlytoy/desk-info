# desk-info — 横屏信息台

智伴教育机器人 1X（GS705B）的**独立桌面信息台**程序，直接绘制 `/dev/fb0` 帧缓冲，
支持原厂语音环境和已部署小智助手的设备。天气无需第三方 API Key。

## 用小智控制台安装时钟

**[下载四款首页 USB 一体包 v1.2.0-beta.2（预发布版）](https://github.com/onlytoy/desk-info/releases/download/clock-panel-v1.2.0-beta.2/desk-clock-usb-v1.2.0-beta.2.zip)** · [版本说明和截图](VERSION.md) · [安装与恢复](clock-panel/README.md)

原厂桌面可直接安装，保留原厂语音，无需先部署小智或旧版时钟。已使用小智与 USB 时钟的用户也可直接更新。新桌面包含四款时钟、七种颜色、三天预报、全国 519 个天气地点、网络电台、每日闹钟和手机管理。

![切换时钟风格与颜色](factory-home/clock-faces/images/live-picker.png)

1. **准备电脑。** 需要 Python 3.8+、可用的 ADB 和 USB 数据线。完整解压新版 ZIP。可独立使用，也可将整个 `clock-panel` 放在小智控制台的 `panel` 旁边。不要与旧目录混用。
2. **启动。** Windows 双击 `clock-panel/start.cmd`，macOS 双击 `start.command`，Linux 在该目录执行 `python3 start.py`。如果打开了小智控制台，点右上角「时钟桌面」。
3. **安装或升级。** 连接一台智伴，待设备启动完成，点「检测 USB 设备」，核对序列号，点「安装或更新」。自动选择对应的保护脚本。脚本或资源无法识别时会停止安装。
4. **重启和检查。** 写入成功后正常重启，等待约两分钟，再检测并点「检查运行状态」。点时间换首页，点天气看预报，左滑点「手机管理」。异常时通过 USB 选择「恢复安装前版本」并正常重启。

**验证范围**　新版桌面功能已在一台运行小智助手的设备上手动部署验证。整合包的原厂直装及恢复流程目前通过模拟测试，尚待未改装设备实测。固件仅主程序不同时会选择兼容测试版保护脚本，可能出现显示异常。详见[选版和故障排查](factory-home/releases/README.md#安装失败时如何选包)。

![USB 双页时钟安装界面](docs/images/clock-usb-faces.png)

已有小智助手、希望继续使用经典时钟的用户可下载 [USB 稳定版 v1.1.0](https://github.com/onlytoy/desk-info/releases/download/clock-panel-v1.1.0/desk-clock-usb-v1.1.0.zip)。已正常运行的设备无需更换。[小智控制台与 USB 准备说明](https://github.com/moyu929/xiaozhi-zhiban#readme)

## 独立时钟桌面的部署基线

旧版单页时钟的部署基线为 2026.11.29。[基础时钟发布记录](factory-home/releases/README.md) · [双页版本记录](VERSION.md)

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
