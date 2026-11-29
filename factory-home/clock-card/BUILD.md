# 独立时钟桌面构建

已验收的设备安装包可直接使用。重新构建需要 Python 3、Pillow、Zig、Nunito 可变字体，以及适用固件的本地原厂文件。 [当前安装包](../releases/README.md)

将从自己设备备份的文件按以下路径放入本地导出目录。构建会核对原厂 `launcher` 的 SHA-256。

- `usr/bin/launcher`
- `usr/local/resource/gb2312.ttf`
- `usr/local/resource/launcher/s800480_style_1/launcher.res`
- `usr/local/resource/launcher/s800480_style_1/launcher_zh_CN.str`

天气程序还需要 `xiaozhi-zhiban/device/assistant` 中的 ARM soft-float mbedTLS 静态库和配套头文件。

```text
python factory-home/clock-card/build.py Nunito.ttf new-package --single-home --factory-root path/to/device-export --assistant-deps path/to/xiaozhi-zhiban/device/assistant
```

构建输出包括 `launcher`、`launcher.res`、`launcher_zh_CN.str`、`libclockcard.so`、`desk-info-weather` 和预览图。同一固件使用发布包中的 `guard`、`run-launcher` 和 `control`。若更换桌面资源，先核对 `guard` 中的资源校验值。
