"""Build the complete USB installer from the tracked runtime, with no network access."""
import hashlib
from pathlib import Path
import argparse
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

from installer import HERE, FILENAME, ARCHIVE_SHA, VOICE_FILE, VOICE_SHA


PYTHON = ("python-3.14.11-embed-amd64.zip", "52b9775fe08eb7344068fb2ea161482cd78fdccbbe921603271cd60aaaec5964")
ADB = ("platform-tools_r37.0.3-win.zip", "89d108360a3bf2924d3bea837239edaccc22fd6ff5befd3787c4348a9fe4f09d")


def verified(folder, spec):
    name, digest = spec
    path = folder / name
    if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
        raise ValueError("校验失败 " + name)
    return ZipFile(path)


def windows_files(cache):
    files = {"WINDOWS.txt": "Windows 10/11 x64 · 请完整解压，双击 start.cmd，详见 README.md。\r\n".encode()}
    with verified(cache, PYTHON) as z:
        for name in z.namelist():
            files["python/" + name] = z.read(name)
    with verified(cache, ADB) as z:
        for name in ("adb.exe", "AdbWinApi.dll", "AdbWinUsbApi.dll", "NOTICE.txt", "source.properties"):
            key = "platform-tools/" + name
            files[key] = z.read(key)
    return files


def build(output, windows=None):
    clock = HERE.parent / "factory-home"
    runtime = (clock / "releases" / FILENAME).read_bytes()
    if hashlib.sha256(runtime).hexdigest() != ARCHIVE_SHA:
        raise ValueError("时钟运行包校验失败")
    files = {FILENAME: runtime, "preview.png": (HERE.parent / "docs/images/nas-apps.png").read_bytes()}
    with verified(clock / "releases", (VOICE_FILE, VOICE_SHA)) as z:
        files["XIAOZHI-LICENSE.txt"] = z.read("XIAOZHI-LICENSE.txt")
    files[VOICE_FILE] = (clock / "releases" / VOICE_FILE).read_bytes()
    docs = HERE.parent / "docs"
    guide = (docs / "nas-music.md").read_text(encoding="utf8")
    guide = guide.replace("../VERSION.md", "VERSION.md")
    files["nas-music.md"] = guide.encode("utf8")
    files["images/nas-first.png"] = (docs / "images/nas-first.png").read_bytes()
    files["images/nas-player.png"] = (docs / "images/nas-player.png").read_bytes()
    # Keep this release section and use links within the offline ZIP.
    notes = (HERE.parent / "VERSION.md").read_text(encoding="utf8")
    guide_check = notes.split("### 旧系统先检测，再决定是否安装", 1)[1].split("## v1.2.0-beta.5.3", 1)[0].strip()
    notes = notes.split("### 三页桌面和动态时钟", 1)[1].split("### 本次验证范围", 1)[0]
    notes = notes.replace("docs/images/nas-apps.png", "preview.png").replace("docs/", "")
    notes = notes.replace("旧 USB 包随附的小智 4.1.5", "旧版 USB 包随附的小智 4.1.5")
    notes = "# 智伴 1X · v1.2.0-beta.5.4 预发布版\n\n[安装与恢复](README.md) · [NAS 设置](nas-music.md)\n\n## 兼容性检测\n\n" + guide_check + "\n\n## 电台音量修复\n\n内置和自定义电台沿用机身音量，开播、切台和重连时不再设定固定值。\n\n## 三页桌面和动态时钟" + notes
    files["VERSION.md"] = notes.replace("\n### ", "\n## ").rstrip().encode("utf8") + b"\n"
    if windows:
        files.update(windows_files(windows))
    for f in ("start.cmd", "start.command", "start.py", "index.html", "installer.py", "compatibility.py",
              "device.sh", "start-desk.sh", "voice-guard.sh", "README.md"):
        text = (HERE / f).read_text(encoding="utf8")
        if f == "README.md":
            text = text.replace("../docs/images/nas-apps.png", "preview.png")
            text = text.replace("../docs/nas-music.md", "nas-music.md")
            text = text.replace("../VERSION.md", "VERSION.md")
        files[f] = (text.replace("\n", "\r\n") if f.endswith(".cmd") else text).encode("utf8")
    with ZipFile(output, "w") as archive:
        for name, blob in files.items():
            info = ZipInfo("clock-panel/" + name)
            info.create_system = 3
            info.external_attr = (0o100755 if name == "start.command" else 0o100644) << 16
            archive.writestr(info, blob, compress_type=ZIP_DEFLATED)
    sha = hashlib.sha256(output.read_bytes()).hexdigest()
    output.with_suffix(".zip.sha256").write_bytes(f"{sha}  {output.name}\n".encode())
    print(output, sha)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("output", type=Path)
    parser.add_argument("--windows", type=Path, help="存放 Python 和 platform-tools 原始 ZIP 的目录")
    args = parser.parse_args()
    build(args.output, args.windows)
