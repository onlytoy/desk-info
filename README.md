# desk-info — 横屏信息台

智伴教育机器人 1X（GS705B）的**独立桌面信息台**程序，直接绘制 `/dev/fb0` 帧缓冲，
在小智助手空闲时接管显示，唤醒后把画面交回原厂界面。天气无需第三方 API Key。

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
