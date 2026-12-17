import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import threading
import unittest
import urllib.error
import urllib.request
import zipfile
from unittest.mock import patch

import installer
import start


class DeviceTransaction(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.base = Path(tmp.name)
        self.root = self.base / "var/upgrade"
        self.root.mkdir(parents=True)
        self.stage = self.base / "stage"
        self.stage.mkdir()
        installer.prepare(self.stage)
        temp = self.base / "tmp"
        temp.mkdir()
        (temp / "sair_state.json").write_text('{"state":"Idle"}')
        self.package = self.root / "desk-clock-standalone"
        self.state = self.root / ".desk-info-panel-v1"
        self.hook = self.root / "test.sh"
        self.before = "#!/bin/sh\n# xwebd\n/var/upgrade/boot_watchdog.sh\n"
        self.hook.write_bytes(self.before.replace("/var/upgrade", self.root.as_posix()).encode())
        for name in ("xwebd", "boot_watchdog.sh"):
            (self.root / name).write_bytes(b"#!/bin/sh\n")
            (self.root / name).chmod(0o755)
        # These files stand in for an unrecognized launcher build and its process.
        self.launcher = self.base / "usr/bin/launcher"
        self.running = self.base / "proc/101/exe"
        for f in (self.launcher, self.running):
            f.parent.mkdir(parents=True)
            f.write_bytes(b"#!/bin/sh\n" + bytes(76982))
            f.chmod(0o755)
        (self.base / "proc/mounts").write_bytes(b"rootfs / rootfs rw 0 0\n")
        self.script = self.base / "device.sh"
        source = (installer.HERE / "device.sh").read_text()
        # Redirect device paths to a temporary filesystem. No ADB or robot needed.
        for path in ["/tmp/", "/var/upgrade", "/usr/bin/launcher", "/usr/local/resource", "/proc/"]:
            source = source.replace(path, self.base.as_posix() + path)
        self.script.write_bytes(source.encode())
        binaries = self.base / "bin"
        binaries.mkdir()
        md5sum = Path(shutil.which("md5sum")).as_posix()
        commands = {
            "df": "echo 'fs 10000 100 9900 1% /var/upgrade'",
            "sync": "exit 0",
            "pidof": "echo 101",
            "md5sum": """case "$1" in
*/usr/bin/launcher)
    if [ -n "$TEST_STOCK" ]; then echo "$TEST_STOCK  launcher"; exit 0; fi ;;
*/s800480_style_1/launcher.res) echo 'a94a465260f88f822f66dacc2e83e6c2  launcher.res';;
*/s800480_style_1/launcher_zh_CN.str) echo '2c0c765b4d7d8ae1563106dce0e3cb83  strings';;
esac
exec """ + f'"{md5sum}" "$@"',
        }
        for name, body in commands.items():
            file = binaries / name
            file.write_bytes(("#!/bin/sh\n" + body + "\n").encode())
            file.chmod(0o755)
        self.env = dict(os.environ, PATH=str(binaries) + os.pathsep + os.environ["PATH"])

    def action(self, name, ok=True):
        r = subprocess.run(["sh", str(self.script), name, self.stage.as_posix()], env=self.env,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        self.assertEqual(r.returncode == 0, ok, r.stdout)
        return r.stdout

    def test_first_install_update_and_restore(self):
        old = self.hook.read_text()
        self.assertIn("自动选择兼容测试版", self.action("install"))
        self.assertEqual((self.package / "guard").read_bytes(), (self.stage / "guard.compat").read_bytes())
        self.assertIn("已安装兼容测试版", self.action("status"))
        self.action("install")
        self.assertEqual(self.hook.read_text().count("# desk-info-panel"), 1)
        self.assertIn("尚未确认", self.action("status"))
        with self.hook.open("a") as f:
            f.write("# later edit\n")
        self.action("restore")
        self.assertFalse(self.package.exists())
        self.assertEqual(old + "# later edit\n", self.hook.read_text())
        self.assertIn("# later edit", self.hook.read_text())
        self.assertNotIn("# desk-info-panel", self.hook.read_text())

    def test_both_variants_equal_their_published_runtime_files(self):
        releases = installer.HERE.parent / "factory-home/releases"
        for suffix, archive in [("", installer.FILENAME),
                                (".compat", "desk-clock-standalone-2026.11.29-compat1.zip")]:
            with zipfile.ZipFile(releases / archive) as z:
                for name in installer.FILES:
                    staged = self.stage / (name + suffix if name == "guard" else name)
                    self.assertEqual(staged.read_bytes(), z.read(name), name)

    def test_exact_match_installs_stable(self):
        self.env["TEST_STOCK"] = "53896a492dba21bf0e6471239eb78777"
        self.assertIn("自动选择正式版", self.action("install"))
        self.assertEqual((self.package / "guard").read_bytes(), (self.stage / "guard").read_bytes())
        self.assertIn("已安装正式版", self.action("status"))
        self.assertFalse((self.package / "guard.compat").exists())

    def test_invalid_hash_or_mounted_launcher_stops_install(self):
        self.env["TEST_STOCK"] = "unreadable"
        self.assertIn("校验值", self.action("install", ok=False))
        del self.env["TEST_STOCK"]
        (self.base / "proc/mounts").write_text("other " + self.launcher.as_posix() + " tmpfs rw 0 0")
        self.assertIn("接管", self.action("install", ok=False))
        self.assertFalse(self.package.exists())
        self.assertFalse(self.state.exists())

    def test_running_clock_keeps_its_version(self):
        # A live clock masks the original launcher and both of its resources.
        runtime = self.base / "tmp/desk-clock-canary-20261123"
        runtime.mkdir()
        (runtime / "accepted").touch()
        (runtime.parent / "desk-clock-start.log").write_text("Standalone desktop started")
        (self.running.parent / "maps").write_text("/tmp/libclockcard.so")
        res = self.base / "usr/local/resource/launcher/s800480_style_1"
        res.mkdir(parents=True)
        for name in installer.FILES:
            shutil.copyfile(self.stage / name, runtime / name)
        shutil.copyfile(runtime / "run-launcher", self.launcher)
        for name in ("launcher.res", "launcher_zh_CN.str"):
            shutil.copyfile(runtime / name, res / name)
        (self.base / "bin/md5sum").unlink()
        for suffix, label in [("", "正式版"), (".compat", "兼容测试版")]:
            shutil.copyfile(self.stage / ("guard" + suffix), runtime / "guard")
            self.assertIn("自动选择" + label, self.action("install"))
            self.assertIn("已验证", self.action("status"))
        (runtime / "guard").write_bytes(b"unknown")
        self.assertIn("无法识别", self.action("install", ok=False))
        self.assertEqual((self.package / "guard").read_bytes(), (self.stage / "guard.compat").read_bytes())

    def test_existing_install_and_interrupted_update(self):
        self.package.mkdir()
        (self.package / "previous-release").write_text("old")
        shutil.copyfile(self.stage / "start-desk.sh", self.root / "start_desk.sh")
        old = self.hook.read_bytes()
        self.action("install")
        self.action("install")
        self.assertEqual(old, self.hook.read_bytes())
        (self.state / "pending").touch()
        self.package.rename(self.state / "old")
        self.action("install", ok=False)
        self.action("restore")
        self.assertEqual((self.package / "previous-release").read_text(), "old")
        self.assertEqual(old, self.hook.read_bytes())

    def test_corrupt_payload_and_unknown_boot_hook(self):
        (self.stage / "guard.compat").write_bytes(b"invalid")
        self.action("install", ok=False)
        self.assertFalse(self.package.exists())
        self.assertFalse((self.state / "baseline").exists())
        self.hook.write_text("#!/bin/sh\nexit 0\n")
        self.assertIn("自定义", self.action("install", ok=False))
        self.assertFalse(self.package.exists())

    def test_guard_recovers_local_launcher_after_failed_health_check(self):
        # Exercise the shipped guard with simulated mounts, manager and processes.
        # Do not run any device executables or signal real processes.
        (self.stage / "desk-info-weather").write_bytes(b"#!/bin/sh\nexit 0\n")
        (self.stage / "desk-info-weather").chmod(0o755)
        guard = (self.stage / "guard.compat").read_text()
        guard = guard.replace("/tmp/desk-clock-canary-20261123", "STAGE_PATH")
        for path in ["/tmp/", "/usr/bin/launcher", "/proc/", "/sys/", "/dev/mqueue/", "/usr/local/resource"]:
            guard = guard.replace(path, self.base.as_posix() + path)
        guard = guard.replace("STAGE_PATH", self.stage.as_posix())
        # Force a failed manager check after the candidate starts.
        proc = self.base / "proc/202"
        proc.mkdir()
        shutil.copyfile(self.stage / "launcher", proc / "exe")
        (proc / "status").write_bytes(b"PPid: 999\n")
        fake = """
echo 101 > running
pidof() {
    case "$1" in
        launcher) cat running ;;
        sair) echo 303 ;;
        manager) echo 404 ;;
    esac
}
mount() { touch mounted; }
umount() { rm -f mounted; }
kill() {
    [ "$1" = -TERM ] || return 1
    if [ "$2" = "$(cat running)" ]; then echo "$2" >> stopped-pids; : > running; fi
}
manager_control() {
    if [ -f mounted ]; then echo 202 > running; else echo 101 > running; fi
}
"""
        script = self.stage / "test-guard.sh"
        script.write_bytes(guard.replace("trap restore EXIT", fake + "trap restore EXIT").encode())
        result = subprocess.run(["sh", script.as_posix()], env=self.env, timeout=20)
        self.assertNotEqual(result.returncode, 0)
        log = (self.stage / "guard.log").read_text()
        self.assertTrue((self.stage / "stopped-pids").exists(), log)
        self.assertEqual((self.stage / "stopped-pids").read_text().splitlines(), ["101", "202"], log)
        self.assertTrue((self.stage / "restored").exists(), log)
        self.assertFalse((self.stage / "recovery-needed").exists(), log)
        self.assertFalse((self.stage / "mounted").exists(), log)
        self.assertEqual((self.stage / "running").read_text().strip(), "101")

    def test_refuse_different_running_desktop(self):
        self.running.write_bytes(b"different")
        self.assertIn("当前运行的桌面", self.action("install", ok=False))
        self.assertFalse(self.package.exists())
        self.assertFalse(self.state.exists())

    def test_refuse_wrong_firmware_and_swapped_usb(self):
        script = self.base / "bin/md5sum"
        source = script.read_bytes()
        for expected in (b"a94a465260f88f822f66dacc2e83e6c2", b"2c0c765b4d7d8ae1563106dce0e3cb83"):
            script.write_bytes(source.replace(expected, b"0" * 32))
            self.assertIn("不匹配", self.action("install", ok=False))
            self.assertFalse(self.package.exists())
        with patch.object(installer, "detect", return_value=("adb", "new")):
            with self.assertRaisesRegex(ValueError, "设备已变化"):
                installer.perform("install", "old")


class BrowserEntry(unittest.TestCase):
    def test_local_page_and_action(self):
        server = start.create()
        self.addCleanup(server.server_close)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        self.addCleanup(server.shutdown)
        url = "http://127.0.0.1:%s" % server.server_port
        page = urllib.request.urlopen(url).read().decode()
        self.assertIn("安装或更新", page)
        self.assertIn("自动选版", page)
        token = page.split("'X-Clock-Token':'")[1].split("'")[0]
        body = json.dumps(dict(action="detect")).encode()
        with self.assertRaises(urllib.error.HTTPError) as err:
            urllib.request.urlopen(url + "/desk-clock/action", data=body)
        self.assertEqual(err.exception.code, 403)
        request = urllib.request.Request(url + "/desk-clock/action", data=body,
                                         headers={"X-Clock-Token": token})
        with patch.object(start, "detect", return_value=("adb", "test-usb")):
            result = json.load(urllib.request.urlopen(request))
        self.assertEqual(result["serial"], "test-usb")


if __name__ == "__main__":
    unittest.main()
