# desk-info — 横屏信息台

智伴教育机器人 1X（GS705B）的**独立桌面信息台**程序，直接绘制 `/dev/fb0` 帧缓冲，
在小智助手空闲时接管显示，唤醒后把画面交回原厂界面。天气无需第三方 API Key。

## 用小智控制台安装时钟

**[下载 USB 时钟安装包 v1.1.0（自动选版 ZIP）](https://github.com/onlytoy/desk-info/releases/download/clock-panel-v1.1.0/desk-clock-usb-v1.1.0.zip)** · [版本说明](https://github.com/onlytoy/desk-info/releases/tag/clock-panel-v1.1.0)

**只需下载一个安装包。** 点击「安装或更新」后，安装器会自动核对原厂桌面。完全匹配时安装正式版，仅 `launcher` 主程序不同时自动安装兼容测试版。若桌面资源不匹配，安装器会停止写入。旧版曾提示“固件或正在运行的桌面与本版本不匹配”的用户，退出旧安装器后换用这个整合包即可重试。[自动选版规则与恢复步骤](factory-home/releases/README.md#安装失败时如何选包)

> **预发布体验**　已有正式版时钟的用户可查看[四款首页、三天预报、网络电台和手机管理](factory-home/clock-faces/README.md)。这是可选扩展，仅适用于 v1.1.0 管理的正式版。首次安装请使用上方稳定版 USB 安装包。

整合包适用于智伴 1X（GS705B）。电脑需要 Python 3.8+ 和 ADB。首次使用小智的用户，请先按上游说明初始化设备、部署助手，用 USB 数据线连接并确认控制台能识别机器人。如果开启了助手的独立待机表情，请先关闭。 [小智控制台与 USB 准备说明](https://github.com/moyu929/xiaozhi-zhiban#readme)

1. **解压到控制台目录。** 如有旧安装器，先移走旧的 `clock-panel` 文件夹。把 ZIP 里的整个 `clock-panel` 文件夹放到小智控制台根目录，与 `panel`、`platform-tools` 同级。
2. **打开安装入口。** 在 `clock-panel` 文件夹里，Windows 双击 `start.cmd`，macOS 双击 `start.command`，Linux 运行 `python3 start.py`。在自动打开的小智控制台右上角点 **时钟桌面**。使用这个启动器打开的控制台才会显示该入口。若单独解压运行，会直接打开时钟安装页，此时 ADB 需在 PATH 或安装器的 `platform-tools` 文件夹中。
3. **安装。** 点 **检测 USB 设备**，核对序列号，再点 **安装或更新**。操作结果会显示实际选用的版本。看到“安装包已校验并写入”后，等助手空闲并正常重启机器人。
4. **验收。** 等助手空闲约两分钟，点 **检查运行状态**。看到“已验证”后，再看屏幕是否显示时钟、唤醒后能否正常对话。要撤回时，点 **恢复安装前版本** 并正常重启。多次更新后仍可恢复到首次使用安装器前的状态。

**电脑上的安装页**。检测到 USB 设备后，安装、检查和恢复按钮会亮起。

![电脑浏览器中的独立时钟安装页，包含检测 USB 设备、安装或更新、检查运行状态和恢复按钮](docs/images/clock-usb-installer.png)

**机器人上的时钟效果**。下图为 2026.11.29 版在智伴 1X 上的屏幕截图。左上角显示城市和天气，底部可进入文件管理和设置。

![智伴 1X 时钟实机截图，显示深圳天气、大字时间、日期和设置入口](factory-home/standalone-clock/device-108-key-lights-after-timeout.png)

## 独立时钟桌面的部署基线

下一次部署采用 2026.11.29 实机验收版。发布记录包含固定安装包、文件校验和恢复方法。 [当前发布记录](factory-home/releases/README.md)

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
