import hashlib
import os
from pathlib import Path
import secrets
import shutil
import subprocess
import tempfile
import zipfile

HERE = Path(__file__).resolve().parent
FILENAME = "desk-clock-standalone-2026.11.29-compat1.zip"
ARCHIVE_SHA = "fdb50097076f0224afd399a80b75f6fa1ced0e30b940cb95a8961737452c48bc"
FILES = "guard run-launcher launcher launcher.res launcher_zh_CN.str libclockcard.so desk-info-weather control".split()


def prepare(target):
    source = HERE if (HERE / FILENAME).is_file() else HERE.parent / "factory-home/releases"
    archive = source / FILENAME
    if hashlib.sha256(archive.read_bytes()).hexdigest() != ARCHIVE_SHA:
        raise ValueError("时钟包校验失败，请重新下载完整安装包。")
    with zipfile.ZipFile(archive) as z:
        for name in FILES:
            (target / name).write_bytes(z.read(name))
    start = HERE / "start-desk.sh"
    if not start.is_file():
        start = HERE.parent / "factory-home/standalone-clock/start-desk.sh"
    shutil.copyfile(start, target / "start-desk.sh")
    sums = ["{}  {}\n".format(hashlib.md5((target / n).read_bytes()).hexdigest(), n)
            for n in FILES + ["start-desk.sh"]]
    (target / "MD5SUMS").write_bytes("".join(sums).encode("ascii"))


def find_adb():
    name = "adb.exe" if os.name == "nt" else "adb"
    for root in (HERE, HERE.parent):
        path = root / "platform-tools" / name
        if path.is_file():
            return str(path)
    adb = shutil.which(name)
    if not adb:
        raise ValueError("找不到 ADB。请将 platform-tools 放到控制台根目录或安装器目录。")
    return adb


def run(args):
    result = subprocess.run(args, capture_output=True, timeout=90)
    output = (result.stdout + result.stderr).decode("utf-8", errors="replace").strip()
    if result.returncode:
        raise ValueError(output or "ADB 命令失败")
    return output


def detect():
    adb = find_adb()
    serial = run([adb, "-d", "get-serialno"]).splitlines()[0]
    if not serial or serial in ("unknown", "offline"):
        raise ValueError("请用 USB 数据线连接一台智伴，并在控制台确认 ADB 已就绪。")
    return adb, serial


def perform(action, expected_serial):
    if action not in ("status", "install", "restore"):
        raise ValueError("操作无效")
    adb, serial = detect()
    if serial != expected_serial:
        raise ValueError("USB 设备已变化，请重新检测后再操作。")
    command = [adb, "-s", serial]
    remote = "/tmp/desk-info-usb-" + secrets.token_hex(8)

    def shell(script):
        # Legacy adbd may discard the device exit code.
        result = run(command + ["shell", script + " && echo DESK_INFO_OK"])
        if result.splitlines()[-1:] != ["DESK_INFO_OK"]:
            raise ValueError(result or "设备命令未完成")
        return "\n".join(result.splitlines()[:-1])

    with tempfile.TemporaryDirectory() as folder:
        folder = Path(folder)
        if action == "install":
            prepare(folder)
        shutil.copyfile(HERE / "device.sh", folder / "device.sh")
        shell("mkdir " + remote)
        try:
            for path in sorted(folder.iterdir()):
                run(command + ["push", str(path), remote + "/" + path.name])
            return shell("sh {0}/device.sh {1} {0}".format(remote, action))
        finally:
            try:
                shell("rm -rf " + remote)
            except (ValueError, OSError, subprocess.TimeoutExpired):
                pass  # USB unplugged: transient files disappear at reboot.
