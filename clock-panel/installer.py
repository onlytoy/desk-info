import gzip
import json
import hashlib
import os
from pathlib import Path
import secrets
import shutil
import subprocess
import tempfile
import zipfile

HERE = Path(__file__).resolve().parent
FILENAME = "desk-clock-runtime-1.2.0-beta.5.3.zip"
ARCHIVE_SHA = "f9d9cc76d18d1c1acb5cdef4cc126623b9f4262e5e22289034e0360df2a94717"
VOICE_FILE = "xiaozhi-voice-4.0.7-desk5.zip"
VOICE_SHA = "388ba0f70c845302e9b5a77f328027e764ceabf045d7579f19ddcde5e2e3a0f4"
FILES = "guard run-launcher launcher launcher.res launcher_zh_CN.str control".split()
EXTRAS = "mobile.gz weather.gz desk-web index.html desk-musicd pods.tgz PODS".split()


def stock_voice_guard(guard):
    # Only replace the assistant-specific probe. Keep the firmware, PID and
    # recovery checks of the selected stable/compatibility guard intact.
    old = b'''idle() { [ "$(cat /tmp/sair_state.json)" = '{"state":"Idle"}' ]; }'''
    new = b'''idle() {
    [ ! -e /var/upgrade/sair ] && [ ! -e /tmp/sair_state.json ] &&
    [ "$(readlink /proc/$voice/exe)" = /usr/bin/sair ] &&
    [ -n "$(pidof manager)" ]
}'''
    if guard.count(old) != 1:
        raise ValueError("无法生成原厂语音保护脚本。")
    return guard.replace(old, new)


def prepare(target):
    source = HERE if (HERE / FILENAME).is_file() else HERE.parent / "factory-home/releases"
    archive = source / FILENAME
    if hashlib.sha256(archive.read_bytes()).hexdigest() != ARCHIVE_SHA:
        raise ValueError("时钟包校验失败，请重新下载完整安装包。")
    with zipfile.ZipFile(archive) as z:
        for name in FILES + EXTRAS + ["guard.compat"]:
            (target / name).write_bytes(z.read(name))
    shutil.copyfile(HERE / "voice-guard.sh", target / "voice-guard.sh")
    checksum = hashlib.md5((target / "voice-guard.sh").read_bytes()).hexdigest()
    (target / "voice-guard.md5").write_bytes(checksum.encode("ascii"))
    runtime = []
    for name, dest in [("mobile.gz", "libclockcard.so"), ("weather.gz", "desk-info-weather")]:
        checksum = hashlib.md5(gzip.decompress((target / name).read_bytes())).hexdigest()
        runtime.append(f"{checksum}  {dest}\n")
    (target / "RUNTIME").write_bytes("".join(runtime).encode("ascii"))
    shutil.copyfile(HERE / "start-desk.sh", target / "start-desk.sh")
    for suffix in ("", ".compat", ".factory", ".compat.factory"):
        if suffix.endswith(".factory"):
            guard = (target / ("guard" + suffix[:-8])).read_bytes()
            (target / ("guard" + suffix)).write_bytes(stock_voice_guard(guard))
        sums = []
        for name in FILES + EXTRAS + ["start-desk.sh", "RUNTIME"]:
            path = target / (name + suffix if name == "guard" else name)
            sums.append(f"{hashlib.md5(path.read_bytes()).hexdigest()}  {name}\n")
        (target / ("MD5SUMS" + suffix)).write_bytes("".join(sums).encode("ascii"))


def prepare_voice(target):
    source = HERE if (HERE / VOICE_FILE).is_file() else HERE.parent / "factory-home/releases"
    archive = source / VOICE_FILE
    if hashlib.sha256(archive.read_bytes()).hexdigest() != VOICE_SHA:
        raise ValueError("小智语音包校验失败，请重新下载完整安装包。")
    with zipfile.ZipFile(archive) as z:
        (target / "sair").write_bytes(z.read("sair"))



def activation_message(raw):
    try:
        data = json.loads(raw)
    except ValueError:
        data = None
    if isinstance(data, dict):
        if data.get("activated") is True:
            return "小智 AI 已激活，可以试试语音对话。"
        code = str(data.get("activation_code", ""))
        if code.isascii() and code.isdigit() and 4 <= len(code) <= 10:
            return f"小智激活码 {code}，请在小智控制台添加设备。请勿分享或截图。"
    return "暂无激活码。请确认已安装小智、重启并连上 Wi-Fi，稍后再试。"


def find_adb():
    name = "adb.exe" if os.name == "nt" else "adb"
    roots = [HERE, HERE.parent]
    for var in ("ANDROID_SDK_ROOT", "ANDROID_HOME"):
        if os.getenv(var):
            roots.append(Path(os.environ[var]))
    if os.name == "nt" and os.getenv("LOCALAPPDATA"):
        roots.append(Path(os.environ["LOCALAPPDATA"]) / "Android/Sdk")
    roots.extend([Path.home() / "Library/Android/sdk", Path.home() / "Android/Sdk"])
    for root in roots:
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
    try:
        lines = run([adb, "-d", "get-serialno"]).splitlines()
    except ValueError as exc:
        raise ValueError("请只连接一台已授权的 USB 设备。\n" + str(exc)) from exc
    serial = lines[0].strip() if lines else ""
    if not serial or serial in ("unknown", "offline"):
        raise ValueError("请用 USB 数据线连接一台智伴，并在控制台确认 ADB 已就绪。")
    return adb, serial


def perform(action, expected_serial):
    if action not in ("status", "inspect", "install", "install-ai", "activation", "restore"):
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

    if action == "activation":
        raw = run(command + ["shell", "cat /tmp/sair_status.json 2>/dev/null || true"])
        return activation_message(raw)

    with tempfile.TemporaryDirectory() as folder:
        folder = Path(folder)
        if action in ("install", "install-ai"):
            prepare(folder)
        if action == "install-ai":
            prepare_voice(folder)
        shutil.copyfile(HERE / "device.sh", folder / "device.sh")
        if action == "inspect":
            from compatibility import manifest
            manifest(folder)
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
