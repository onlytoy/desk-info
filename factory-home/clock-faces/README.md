# 智伴 1X 双页时钟桌面

[下载 v1.2.0-beta.1 预发布扩展](https://github.com/onlytoy/desk-info/releases/tag/clock-faces-v1.2.0-beta.1) · [安装与恢复](INSTALL.md) · [519 个天气地点](城市清单.md) · [稳定版 USB 安装器](../../README.md)

在时间上点一下就能换风格或颜色。四款首页共用天气、电台、闹钟和颜色设置，上次选中的款式会在重启后保留。

| 星球伙伴 | 山湖晨光 |
| --- | --- |
| ![星空、机器人与农历](images/live-space.png) | ![指针和数字时间](images/live-lake.png) |
| **复古翻页** | **极简大字** |
| ![静态机械翻页外观](images/live-flip.png) | ![原有大字时钟](images/live-basic.png) |

## 在设备上使用

- **时钟**　点时间，从四种首页风格和七种数字颜色中选择。翻页款按分钟刷新数字，无翻动动画。三款新首页支持 2020 至 2049 年的离线农历。
- **天气**　点天气区域查看今天、明天、后天的预报，显示最低温、最高温和最高降水概率。点右上角「切换城市」按省份选择。天气需要联网。
- **应用**　从首页向左滑，进入网络电台、闹钟、文件管理和设置。向右滑返回。电台有四个内置频道，可设置定时停止。每日闹钟支持稍后五分钟再响，需要保持设备开机。

| 风格和颜色 | 三天预报 |
| --- | --- |
| ![选择时钟](images/live-picker.png) | ![三天预报](images/live-forecast.png) |

## 手机管理

在应用页顶端点「手机管理」。手机连接同一 Wi-Fi 后打开屏幕显示的地址，输入八位配对码。网页服务直接运行在智伴上，电脑无需保持开机。

在「电台」中可管理最多 16 个自定义台，请使用有权收听的 HTTP 或 HTTPS 直播流直链，能否播放取决于设备播放器与电台服务。「闹钟」支持一个每天重复的闹钟。在「桌面」中选择首页、颜色、天气地点，向下滚动后点「应用到智伴」。浏览器会记住配对信息，公用设备请点「断开并忘记配对」。仅在可信局域网使用，HTTP 管理端口 9002 不要映射到公网。

<img src="images/real-apps.png" width="60%" alt="应用页"> <img src="images/phone-faces.png" width="31%" alt="手机管理页">

## 兼容性

桌面和手机网页在智伴 1X（GS705B，800 × 480，小智助手 4.0.7）上通过手动部署验证。USB 扩展脚本在模拟目录通过安装、恢复和拒绝不匹配文件的测试，尚未在其他设备上走完整 USB 流程。只支持由 v1.1.0 管理且通过检查的正式版时钟。首次安装、兼容测试版、其他固件请先看[安装说明](INSTALL.md)。

## 从源码构建

使用 Windows、Python 3.13、Zig 0.13.0。准备 Nunito 可变字体、从本机导出的原厂资源目录（含 gb2312.ttf）、[小智助手](https://github.com/moyu929/xiaozhi-zhiban) 的 device/assistant 目录（含 lib/mbedtls/include 与 lib_sf 的三个 mbedTLS 静态库）。在本目录运行以下命令，按本地位置调整路径。请为构建输出使用独立目录。

```powershell
py -3 -m pip install Pillow pyelftools resvg-py
py -3 build_release.py --zig C:/tools/zig/zig.exe --out ../../build/faces --resource C:/device-export/usr/local/resource --assistant C:/xiaozhi-zhiban/device/assistant --nunito C:/fonts/Nunito.ttf
py -3 test_addon.py ../../build/faces/desk-clock-faces-v1.2.0-beta.1.zip
```

构建使用同一仓库里的 [clock-card](../clock-card/BUILD.md) 和天气服务源码。scenes.py 生成原创矢量背景，previews.py 调用桌面绘图代码生成缩略图，build_release.py 更新包内的校验值并输出 ZIP 和 SHA-256。模拟安装测试在 Windows 上需要 Git Bash。

天气来自 [Open-Meteo](https://open-meteo.com/)（[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)），按北京时间获取，显示时对气温取整并将天气代码转换成中文。地点参考[和风天气城市列表](https://github.com/qwd/LocationList) v202506200，部分地区使用代表地点坐标。catalog.json 的顺序即已保存的城市编号，扩展时只在末尾追加。农历月初表来自 .NET ChineseLunisolarCalendar。
