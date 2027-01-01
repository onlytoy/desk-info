"""USB compatibility checks. The report is assembled from allowlisted facts only."""
import hashlib
import re
import zipfile
import subprocess
import tempfile
from pathlib import Path

import installer

VERSION = "v1.2.0-beta.5.4"
TOOLS = "md5sum awk grep cmp cut pidof readlink df du tar gzip start-stop-daemon mount umount seq".split()
FILES = ("launcher", "launcher.res", "launcher_zh_CN.str")
LABELS = {"install": "只装或更新桌面", "install-ai": "桌面＋小智 AI"}
TITLES = {"stable": "匹配", "compat": "兼容测试版", "blocked": "暂不兼容", "retry": "检测未完成",
          "space": "空间不足", "existing": "已有助手"}
DESKTOP = {"system": "系统桌面路径", "clock": "运行中的时钟桌面", "mounted": "其他挂载"}
VOICE = {"factory": "原厂语音", "assistant": "已有助手", "bundled": "安装包已部署助手", "unknown": "未识别"}
RETRY = ("请等待", "请等原厂", "另一项操作", "临时空间", "无法读取")
UNKNOWN = "未确认"


def manifest(folder):
    """Use local reference hashes instead of uploading the application or voice payload."""
    with tempfile.TemporaryDirectory() as temp:
        local = Path(temp)
        installer.prepare(local)
        installer.prepare_voice(local)
        files = list(local.iterdir()) + [folder / "device.sh"]
        rows = []
        for file in sorted(files):
            data = file.read_bytes()
            kb = (len(data) + 4095) // 4096 * 4
            rows.append(f"{file.name} {hashlib.md5(data).hexdigest()} {kb}\n")
        (folder / "manifest").write_bytes("".join(rows).encode("ascii"))


def facts(raw, model):
    # Do not include spontaneous ADB logs, shell errors or unrecognized device strings.
    lines = [line.strip() for line in raw.splitlines() if line.startswith("ZB ")]
    if not lines or lines[0] != "ZB begin" or lines[-1] != "ZB end":
        raise ValueError("incomplete")
    def field(key, pattern):
        for line in lines:
            match = re.fullmatch("ZB " + key + " (" + pattern + ")", line)
            if match:
                return match[1]
        return UNKNOWN
    arch = field("arch", r"armv[5678]l|aarch64|x86_64|i[3-6]86|mips(?:el)?")
    kernel = field("kernel", r"[0-9]{1,2}(?:\.[0-9]{1,3}){1,3}")
    screen = field("screen", r"[0-9]{2,4},[0-9]{2,4}")
    desktop = field("desktop", "system|clock|mounted")
    voice = field("voice", "factory|assistant|bundled|unknown")
    available = field("free", "[0-9]{1,8}")
    missing = [k for k in TOOLS if "ZB missing " + k in lines]
    running = [k for k in ("launcher", "manager", "sair") if "ZB running " + k in lines]
    details = [f"USB 机型  {model}", f"处理器  {arch}    内核  {kernel}",
               f"帧缓冲虚拟尺寸  {screen}", f"桌面  {DESKTOP.get(desktop, UNKNOWN)}",
               f"语音  {VOICE.get(voice, UNKNOWN)}", "运行中的进程  " + ("、".join(running) or UNKNOWN),
               "缺少的系统工具  " + ("、".join(missing) or "未发现"),
               f"升级分区可用  {available} KiB", "临时分区可用  " + field("tmp", "[0-9]{1,8}") + " KiB"]
    current = desktop == "clock" and "ZB runtime current" in lines
    if current:
        details.append("桌面和天气运行文件与本包一致，无需为检测而重装。")
    for name in FILES:
        value = field("file " + re.escape(name), "[0-9a-f]{32} [0-9]{1,9}")
        if value == UNKNOWN:
            details.append(name + "  缺失或不可读")
        else:
            digest, size = value.split()
            details.append(f"{name}  {size} 字节  MD5 {digest}")
    if desktop != "system":
        details.append("当前路径可能被时钟桌面挂载覆盖，校验值不能代表原厂文件。")

    script = (installer.HERE / "device.sh").read_text(encoding="utf-8")
    reasons = set(re.findall(r"fail '([^'\n]+)'", script))
    results = {}
    for action in LABELS:
        key = "ZB check " + action
        block = []
        if lines.count(key) == 1:
            for line in lines[lines.index(key) + 1:]:
                if line.startswith("ZB check "):
                    break
                block.append(line)
        reason = next((s[10:] for s in block if s.startswith("ZB reason ") and s[10:] in reasons), "")
        passed = [s.split() for s in block if re.fullmatch("ZB pass (stable|compat) (factory|assistant|bundled)", s)]
        space = next((s.split()[3:] for s in block if re.fullmatch(r"ZB space [0-9]{1,8} [0-9]{1,7} [0-9]{1,7}", s)), None)
        if space:
            details.append(f"{LABELS[action]}预计需  {space[0]} KiB    临时空间  {space[1]} KiB")
        if missing:
            status, reason = "blocked", "缺少系统工具，请导出报告供适配。"
        elif arch not in ("armv7l", "armv8l", UNKNOWN):
            status, reason = "blocked", "处理器架构与此安装包不匹配。"
        elif reason.startswith("设备可写区空间不足"):
            status = "space"
            reason = "升级分区空间不足，请保留原有文件。"
            if space and available.isdigit():
                short = max(0, int(space[0]) - int(available))
                reason = f"可用 {available} KiB，预计需 {space[0]} KiB，差 {short} KiB。"
            if current:
                reason += "现有桌面与本包一致，无需重装。"
        elif action == "install-ai" and voice in ("assistant", "bundled") and reason.startswith(("已有助手","检测到旧包")):
            status, reason = "existing", "已有小智将保留，无需再次安装语音。"
        elif reason:
            status = "retry" if any(word in reason for word in RETRY) else "blocked"
        elif len(passed) != 1 or "ZB blocked" in block or not space or available == UNKNOWN or int(available) < int(space[0]):
            status, reason = "retry", "设备检查结果不完整，请重新检测。"
        elif screen != UNKNOWN and not any(int(screen.split(",")[0]) == w and int(screen.split(",")[1]) % h == 0
                                           for w, h in ((480, 800), (800, 480))):
            status, reason = "retry", "屏幕尺寸与目标机型不符，请核对型号并反馈报告。"
        elif model != "GS705B" or arch == UNKNOWN:
            status, reason = "retry", "无法确认 GS705B 机型或处理器，请先反馈报告。"
        else:
            status = passed[0][2]
            if status == "compat":
                reason = "使用兼容保护脚本，仍有显示异常风险，请先确认可恢复。"
            elif desktop == "clock":
                reason = "已识别当前时钟，可沿用原有保护脚本升级。"
            else:
                reason = "通过安装前检查。"
            if action == "install-ai" and passed[0][3] == "bundled" and voice == "bundled":
                reason += "已装小智，建议只更新桌面。"
        results[action] = (status, reason)
    return results, details


def report(serial, version, results, details):
    version = version if isinstance(version, str) and re.fullmatch(r"[0-9]\.[0-9]{1,2}(?:\.[0-9]{1,2})?", version) else "未填写"
    rows = [{"action": key, "label": LABELS[key], "status": state, "title": TITLES[state],
             "reason": reason, "allowed": state in ("stable", "compat")} for key, (state, reason) in results.items()]
    title = "智伴 1X USB 兼容性检测"
    lines = [title, "安装包  " + VERSION, "用户填写的系统版本  " + version, ""]
    lines.extend(row["label"] + " · " + row["title"] + "  " + row["reason"] for row in rows)
    lines.extend(["", *details, "", "本次仅检测，未安装。结果仅反映当前设备状态，不保证全部功能正常。"])
    return dict(serial=serial, rows=rows, report="\n".join(lines) + "\n",
                message="兼容性检测完成，尚未安装。" if rows[0]["allowed"] else "请查看检测原因，可导出报告反馈。")


def inspect_usb(version=""):
    serial = ""
    def incomplete(reason):
        return report(serial, version, {k: ("retry", reason) for k in LABELS}, [])
    try:
        adb, serial = installer.detect()
        devices = installer.run([adb, "devices", "-l"])
        row = next((line.split() for line in devices.splitlines() if line.split()[:2] == [serial, "device"]), [])
        if not row:
            serial = ""
            return incomplete("USB 设备已变化，请只连接一台智伴并重试。")
        model = next((part[6:] for part in row if part.startswith("model:")), "")
        if model and model != "GS705B":
            return report("", version, {k: ("blocked", "USB 机型与 GS705B 不符，请核对智伴型号。") for k in LABELS},
                          ["USB 机型  其他"])
    except (ValueError, OSError, subprocess.TimeoutExpired) as exc:
        msg = str(exc).lower()
        if "unauthorized" in msg:
            return incomplete("设备未授权 ADB，请完成授权后重试。")
        if "more than one" in msg or "multiple devices" in msg:
            return incomplete("检测到多台 USB 设备，请只连接一台智伴。")
        if "offline" in msg:
            return incomplete("USB 设备离线，请检查连接后重试。")
        return incomplete("无法连接 USB。请检查数据线、驱动、ADB 授权及设备供电。")
    try:
        raw = installer.perform("inspect", serial)
        results, details = facts(raw, model or UNKNOWN)
    except (ValueError, OSError, subprocess.TimeoutExpired, KeyError, EOFError, zipfile.BadZipFile):
        serial = ""
        return incomplete("检测中断或文件不完整。请检查 USB 连接、临时空间和安装包后重试。")
    return report(serial, version, results, details)
