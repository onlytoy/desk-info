import gzip
import hashlib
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
        for path in ["/tmp/", "/var/upgrade", "/usr/bin/launcher", "/usr/bin/sair", "/usr/local/resource", "/proc/"]:
            source = source.replace(path, self.base.as_posix() + path)
        self.script.write_bytes(source.encode())
        binaries = self.base / "bin"
        binaries.mkdir()
        md5sum = Path(shutil.which("md5sum")).as_posix()
        commands = {
            "uname": 'case "$1" in -m) echo armv7l;; *) echo 3.10.0;; esac',
            "mount": "exit 0",
            "umount": "exit 0",
            "df": "echo 'fs 10000 100 9900 1% /var/upgrade'",
            "sync": "exit 0",
            "start-stop-daemon": "exit 0",
            "readlink": 'echo "' + self.base.as_posix() + '/usr/bin/sair"',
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
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", timeout=90)
        self.assertEqual(r.returncode == 0, ok, r.stdout)
        return r.stdout

    def factory(self):
        for path in (self.hook, self.root / "xwebd", self.root / "boot_watchdog.sh",
                     self.base / "tmp/sair_state.json"):
            path.unlink()
        (self.launcher.parent / "sair").write_bytes(self.running.read_bytes())
        self.env["TEST_STOCK"] = "53896a492dba21bf0e6471239eb78777"

    def test_previous_bundled_voice_and_private_data(self):
        self.factory()
        installer.prepare_voice(self.stage)
        self.action("install-ai")
        with zipfile.ZipFile(installer.HERE.parent/"factory-home/releases/xiaozhi-voice-4.1.5.zip") as z:
            old = z.read("sair")
        (self.root/"sair").write_bytes(old)
        (self.state/"voice.md5").write_bytes(hashlib.md5(old).hexdigest().encode())
        prefs = self.root / "desk-mobile"
        prefs.mkdir()
        files = ["music.access", "pair", "daily", "pod-10", "card.resume", "station-08"]
        for name in files:
            (prefs/name).write_bytes(b"private fixture")
        self.action("install-ai", ok=False)
        self.assertIn("4.1.5", self.action("install"))
        self.assertEqual((self.root/"sair").read_bytes(), old)
        self.action("restore")
        for name in files:
            self.assertEqual((prefs/name).read_bytes(), b"private fixture")

    def test_media_corruption_rejected_before_install(self):
        self.factory()
        for name in ["pods.tgz", "PODS", "desk-musicd", "index.html"]:
            path = self.stage/name
            original = path.read_bytes()
            path.write_bytes(b"broken")
            self.action("install", ok=False)
            self.assertFalse(self.hook.exists())
            self.assertFalse(self.package.exists())
            path.write_bytes(original)

    def test_combined_upgrade_restore(self):
        self.factory()
        self.action("install")
        installer.prepare_voice(self.stage)
        self.action("install-ai")
        voice = self.root / "sair"
        self.assertEqual(voice.read_bytes(), (self.stage/"sair").read_bytes())
        self.assertFalse((self.package/".factory-voice").exists())
        self.assertEqual((self.package/"guard").read_bytes(), (self.stage/"guard").read_bytes())
        self.assertFalse((self.root/"xwebd").exists())
        self.assertNotIn("telnet", self.hook.read_text())
        self.action("install")
        self.assertEqual(self.hook.read_text().count("# desk-info-voice"), 1)
        voice.write_bytes(b"changed")
        self.action("restore", ok=False)
        self.assertEqual(voice.read_bytes(), b"changed")
        voice.write_bytes((self.stage/"sair").read_bytes())
        self.action("restore")
        for path in (self.package, self.hook, self.state, voice):
            self.assertFalse(path.exists())

    def test_combined_refuses_existing_or_damaged(self):
        installer.prepare_voice(self.stage)
        self.action("install-ai", ok=False)
        self.factory()
        (self.stage/"sair").write_bytes(b"bad")
        self.action("install-ai", ok=False)
        self.assertFalse((self.root/"sair").exists())
        self.assertFalse(self.hook.exists())

    def test_combined_first_install_boot_fallback(self):
        self.factory()
        installer.prepare_voice(self.stage)
        self.action("install-ai")
        script = self.state/"voice-guard.sh"
        src = script.read_text().replace("/var/upgrade", self.root.as_posix())
        src = src.replace("sleep 120", "exit 0")
        script.write_bytes(src.encode())
        (self.state/"short-boots").write_bytes(b"3")
        subprocess.run(["sh", str(script)], check=True, env=self.env)
        self.assertFalse((self.root/"sair").exists())
        self.assertTrue((self.state/"voice-disabled").exists())
        self.action("status", ok=False)
        self.action("restore")
        self.assertFalse(self.hook.exists())

    def test_factory_usb_direct_repeat_restore(self):
        self.factory()
        self.assertIn("保留原厂语音", self.action("install"))
        self.assertEqual((self.package/"guard").read_bytes(), (self.stage/"guard.factory").read_bytes())
        self.assertTrue((self.package/".factory-voice").is_file())
        self.assertTrue((self.package/"desk-web").is_file())
        self.action("install")
        self.assertEqual(self.hook.read_text().count("# desk-info-panel"), 1)
        self.action("restore")
        self.assertFalse(self.hook.exists())
        self.assertFalse(self.package.exists())
        self.assertEqual(self.running.read_bytes(), self.launcher.read_bytes())

    def test_stock_and_assistant_boot(self):
        # Run the real boot script with simulated daemons and a private filesystem.
        for stock in (False, True):
            with self.subTest(stock=stock):
                if stock:
                    self.factory()
                self.action("install")
                self.assert_boot(stock)
                self.action("restore")

    def assert_boot(self, stock):
        runtime = self.base/"tmp/desk-clock-canary-20261123"
        if runtime.exists():
            shutil.rmtree(runtime)
        bootstrap = (self.package/"start-desk.sh").read_text(encoding="utf8")
        for path in ["/tmp/", "/var/upgrade", "/usr/bin/sair", "/proc/", "/sys/"]:
            bootstrap = bootstrap.replace(path, self.base.as_posix() + path)
        usb = self.base/"sys/class/android_usb/android0"
        usb.mkdir(parents=True, exist_ok=True)
        (usb/"state").write_text("DISCONNECTED")
        (usb/"functions").write_text("mass_storage,adb")
        fake = """
# Simulate one hour on charger power and reject startup before the button.
ticks=0
sleep() {
    ticks=$((ticks+$1))
    if [ "$ticks" = 5 ]; then ticks=3595; fi
    if [ "$ticks" -ge 3600 ] && [ "$ticks" -lt 3620 ]; then
        echo CONFIGURED > "$usb/state"
    elif [ "$ticks" -ge 3620 ]; then
        echo DISCONNECTED > "$usb/state"
    fi
    if [ "$ticks" -gt 3700 ]; then exit 2; fi
}
pidof() { case "$1" in desk-web|desk-musicd|podsync) return 1;; *) [ "$ticks" -ge 3600 ] && echo 101;; esac; }
start-stop-daemon() {
    case "$4" in
        */guard) [ "$ticks" -ge 3627 ] || exit 1; touch "$runtime/live" "$runtime/accepted" ;;
        */desk-web) touch "$runtime/web-started" ;;
        */desk-musicd) touch "$runtime/music-started" ;;
        */podsync) touch "$runtime/pods-started" ;;
        *) return 1 ;;
    esac
}
"""
        boot = self.base/"test-boot.sh"
        boot.write_bytes((fake+bootstrap).encode())
        # MD5 test double fakes factory resource digests only for direct probes.
        result = subprocess.run(["sh", str(boot)], env=self.env, timeout=60)
        self.assertEqual(result.returncode, 0, (runtime.parent/"desk-clock-start.log").read_text(encoding="utf8", errors="replace")[-700:])
        for name in ("keep", "web-started", "music-started", "pods-started", "desk-musicd", "desk-web", "libclockcard.so", "desk-info-weather"):
            self.assertTrue((runtime/name).is_file(), name)
        for line in (self.package/"RUNTIME").read_text().splitlines():
            digest, name = line.split()
            self.assertEqual(hashlib.md5((runtime/name).read_bytes()).hexdigest(), digest)
        self.assertIn(b"manager_control", (runtime/"guard").read_bytes())
        self.assertEqual(stock, b"readlink" in (runtime/"guard").read_bytes())

    def test_upgrade_managed_v11_preserves_preferences_and_restore(self):
        self.env["TEST_STOCK"] = "53896a492dba21bf0e6471239eb78777"
        self.action("install")
        original = installer.HERE.parent/"factory-home/standalone-clock/start-desk.sh"
        shutil.copyfile(original, self.package/"start-desk.sh")
        with zipfile.ZipFile(installer.HERE.parent/"factory-home/releases/desk-clock-standalone-2026.11.29.zip") as z:
            for f in ("guard", "libclockcard.so", "desk-info-weather"):
                (self.package/f).write_bytes(z.read(f))
        prefs = self.root/"desk-mobile"
        prefs.mkdir()
        (prefs/"face").write_bytes(b"3\n")
        (self.root/"desk-clock-city").write_bytes(b"320\n")
        self.action("install")
        self.assertEqual(self.hook.read_text().count("# desk-info-panel"),1)
        self.assertTrue((self.package/"weather.gz").exists())
        self.action("restore")
        self.assertEqual((prefs/"face").read_bytes(),b"3\n")
        self.assertEqual((self.root/"desk-clock-city").read_bytes(),b"320\n")
        self.assertFalse(self.package.exists())

    def test_factory_refuses_custom_hook_or_partial_assistant(self):
        self.factory()
        self.hook.write_bytes(b"#!/bin/sh\n# custom\n")
        self.assertIn("自定义", self.action("install", ok=False))
        self.hook.unlink()
        (self.root / "sair").write_bytes(b"custom")
        self.assertIn("原厂语音", self.action("install", ok=False))
        self.assertFalse(self.package.exists())
        self.assertFalse(self.hook.exists())

    def test_out_of_space_and_corrupt_mobile(self):
        self.factory()
        path = self.base/"bin/df"
        old = path.read_bytes()
        path.write_bytes(old.replace(b"9900", b"10"))
        self.assertIn("空间不足", self.action("install", ok=False))
        path.write_bytes(old)
        (self.stage/"mobile.gz").write_bytes(b"bad-data")
        self.action("install", ok=False)
        self.assertFalse(self.hook.exists())
        self.assertFalse(self.package.exists())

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

    def test_standalone_guard_preserves_firmware_and_recovery_checks(self):
        for suffix in ("", ".compat"):
            regular = (self.stage/("guard"+suffix)).read_bytes()
            stock = (self.stage/("guard"+suffix+".factory")).read_bytes()
            self.assertEqual(stock, installer.stock_voice_guard(regular))
            self.assertIn(b'readlink /proc/$voice/exe', stock)
            self.assertIn(b'/usr/bin/sair', stock)
            self.assertIn(b'trap restore EXIT', stock)
            self.assertIn(b'[ "$(pidof sair)" = "$voice" ]', stock)
            self.assertIn(b'stock_res=a94a465260f88f822f66dacc2e83e6c2', stock)

    def test_factory_keeps_unrelated_changes_to_boot_file(self):
        self.factory()
        self.action("install")
        with self.hook.open("ab") as hook:
            hook.write(b"# owner edit\n")
        self.action("restore")
        self.assertEqual(self.hook.read_bytes(), b"#!/bin/sh\n# owner edit\n")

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
        for filename, dest in (("mobile.gz","libclockcard.so"),("weather.gz","desk-info-weather")):
            (runtime / dest).write_bytes(gzip.decompress((self.stage/filename).read_bytes()))
        shutil.copyfile(self.stage/"desk-web", runtime/"desk-web")
        (self.base/"proc/102").mkdir()
        shutil.copyfile(self.stage/"desk-web", self.base/"proc/102/exe")
        import tarfile
        pods = runtime.parent / "desk-pods"
        pods.mkdir()
        with tarfile.open(self.stage/"pods.tgz") as z:
            (pods/"podsync").write_bytes(z.extractfile("podsync").read())
        shutil.copyfile(self.stage/"desk-musicd", runtime/"desk-musicd")
        for pid, source in ((103, runtime/"desk-musicd"), (104, pods/"podsync")):
            exe = self.base / f"proc/{pid}/exe"
            exe.parent.mkdir()
            shutil.copyfile(source, exe)
        (self.base/"bin/pidof").write_bytes(b'#!/bin/sh\ncase "$1" in desk-web) echo 102;; desk-musicd) echo 103;; podsync) echo 104;; *) echo 101;; esac\n')
        shutil.copyfile(runtime / "run-launcher", self.launcher)
        for name in ("launcher.res", "launcher_zh_CN.str"):
            shutil.copyfile(runtime / name, res / name)
        (self.base / "bin/md5sum").unlink()
        for suffix, label in [("", "正式版"), (".compat", "兼容测试版")]:
            shutil.copyfile(self.stage / ("guard" + suffix), runtime / "guard")
            results, _ = self.inspect_device()
            self.assertEqual(results["install"][0], "compat" if suffix else "stable")
            self.assertIn("自动选择" + label, self.action("install"))
            self.assertIn("已验证", self.action("status"))
        (runtime / "guard").write_bytes(b"unknown")
        self.assertIn("无法识别", self.action("install", ok=False))
        self.assertEqual((self.package / "guard").read_bytes(), (self.stage / "guard.compat").read_bytes())

    def test_radio_leaves_volume_to_native_player(self):
        player = gzip.decompress((self.stage / "mobile.gz").read_bytes())
        for name in (b"mp_open", b"mp_set_file", b"mp_play"):
            self.assertIn(name + b"\0", player)
        self.assertNotIn(b"mp_set_volume", player)

    def test_known_manual_overlay_uses_shared_files_and_restores(self):
        self.package.mkdir()
        for name in installer.FILES:
            shutil.copyfile(self.stage/name, self.package/name)
        for name in ("libclockcard.so", "desk-info-weather"):
            (self.package/name).write_bytes(b"baseline")
        legacy = self.root / "start_desk.sh"
        legacy.write_bytes(b"known synthetic manual startup\n")
        self.script.write_bytes(self.script.read_bytes().replace(
            b"884b22809e28be4746c1000d87a8aaaf", hashlib.md5(legacy.read_bytes()).hexdigest().encode()))
        self.hook.write_bytes((f'[ ! -x {legacy.as_posix()} ] || {legacy.as_posix()} &\n').encode())
        original_hook = self.hook.read_bytes()
        prefs = self.root / "desk-mobile"
        prefs.mkdir()
        (prefs/"pair").write_bytes(b"private")
        for name in ("pods.tgz", "mobile.gz", "weather.gz"):
            shutil.copyfile(self.stage/name,prefs/name)
        df = self.base/"bin/df"
        df.write_bytes(df.read_bytes().replace(b"9900",b"1205"))
        (prefs/"mobile.gz").write_bytes(b"changed")
        self.assertIn("空间不足",self.action("install",ok=False))
        shutil.copyfile(self.stage/"mobile.gz",prefs/"mobile.gz")
        self.assertIn("原位复用",self.action("install"))
        # A migrated device has space for the changed desktop only if
        # identical resources stay in their original, verified locations.
        (prefs/"mobile.gz").write_bytes(b"previous desktop kept for rollback")
        self.assertIn("原位复用",self.action("install"))
        self.assertTrue((self.package/"mobile.gz").is_file())
        self.assertFalse((self.package/"launcher.res").exists())
        self.assert_boot(False)
        self.assertEqual((self.base/"tmp/desk-clock-canary-20261123/launcher.res").read_bytes(),
                         (self.stage/"launcher.res").read_bytes())
        self.assertFalse((self.package/"pods.tgz").exists())
        self.assertEqual(self.hook.read_bytes(),original_hook)
        self.assertEqual((self.state/"original/libclockcard.so").read_bytes(),b"baseline")
        self.action("restore")
        self.assertEqual((self.package/"libclockcard.so").read_bytes(),b"baseline")
        self.assertEqual(legacy.read_bytes(),b"known synthetic manual startup\n")
        self.assertEqual((prefs/"pair").read_bytes(),b"private")
        self.assertEqual((prefs/"mobile.gz").read_bytes(),b"previous desktop kept for rollback")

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
        guard = (self.stage / "guard.compat").read_text(encoding="utf8")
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

    def inspect_device(self):
        import compatibility
        # Only the manifest and the check script are sent by the real client.
        probe = self.base / "inspection"
        probe.mkdir(exist_ok=True)
        shutil.copyfile(self.script, probe / "device.sh")
        compatibility.manifest(probe)
        snapshot = lambda: {p.relative_to(self.root): p.read_bytes() if p.is_file() else None
                            for p in self.root.rglob("*")}
        before = snapshot()
        saved = self.stage
        self.stage = probe
        try:
            data = self.action("inspect")
        finally:
            self.stage = saved
        self.assertEqual(before, snapshot())
        self.assertFalse((self.base / "tmp/.desk-info-panel-lock").exists())
        return compatibility.facts(data, "GS705B")

    def test_check_factory_and_compat(self):
        self.factory()
        results, details = self.inspect_device()
        self.assertEqual([r[0] for r in results.values()], ["stable", "stable"], (results, details))
        self.env["TEST_STOCK"] = "f"*32
        results, details = self.inspect_device()
        self.assertEqual([r[0] for r in results.values()], ["compat", "compat"])
        self.assertTrue(any("launcher " in s and "76992" in s for s in details))
        self.assertIn("兼容测试版", self.action("install"))

    def test_check_space_and_voice(self):
        results, _ = self.inspect_device()
        self.assertEqual(results["install"][0], "compat")
        self.assertEqual(results["install-ai"][0], "existing")
        self.factory()
        df = self.base/"bin/df"
        df.write_bytes(b"""#!/bin/sh
if [ "$2" = /tmp ]; then echo 'tmp 10000 100 9900 1% /tmp'
else echo 'fs 10000 7100 2900 71% /var/upgrade'; fi
""")
        results, _ = self.inspect_device()
        self.assertEqual(results["install"][0], "stable")
        self.assertEqual(results["install-ai"][0], "space")

    def test_check_wrong_resources_and_pending(self):
        self.factory()
        script = self.base / "bin/md5sum"
        script.write_bytes(script.read_bytes().replace(b"a94a465260f88f822f66dacc2e83e6c2", b"a"*32))
        results, _ = self.inspect_device()
        self.assertEqual(results["install"][0], "blocked")
        self.assertIn("不匹配",results["install"][1])
        self.state.mkdir()
        (self.state/"pending").touch()
        results,_ = self.inspect_device()
        self.assertIn("中断",results["install"][1])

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
    def test_check_usb_transaction(self):
        import compatibility
        commands = []
        def adb(cmd):
            commands.append(cmd)
            if cmd[-2:] == ["devices", "-l"]:
                return "EXAMPLE device model:GS705B"
            if cmd[3] == "shell":
                if "device.sh inspect" in cmd[-1]:
                    return "ZB begin\nZB arch armv7l\nZB free 7000\nZB check install\nZB space 7000 2420 2164\nZB pass stable factory\nZB end\nDESK_INFO_OK"
                return "DESK_INFO_OK"
            return ""
        with patch.object(installer,"detect",return_value=("adb","EXAMPLE")), patch.object(installer,"run",side_effect=adb):
            result = compatibility.inspect_usb("1.0")
        self.assertTrue(result["rows"][0]["allowed"])
        self.assertFalse(result["rows"][1]["allowed"])
        self.assertEqual({Path(c[-1]).name for c in commands if "push" in c}, {"manifest", "device.sh"})
        self.assertTrue(all("/tmp/desk-info-usb-" in c[-1] for c in commands if "shell" in c or "push" in c))
        self.assertIn("rm -rf /tmp/desk-info-usb-",commands[-1][-1])
        self.assertNotIn("EXAMPLE",result["report"])

    def test_check_incomplete_data_never_enables_install(self):
        import compatibility
        raw = ("ZB begin\nZB arch armv7l\nZB free 9000\nZB check install\n"
               "ZB space 9000 2550 2294\nZB pass stable factory\nZB end\n")
        for sample in (raw.replace("ZB free 9000", "ZB screen 1024,768\nZB free 9000"),
                       raw.replace("ZB arch armv7l", "ZB arch armv7l\nZB missing gzip"),
                       raw.replace("ZB free 9000", "ZB free invalid"), raw.replace("ZB pass", "unknown")):
            rows, _ = compatibility.facts(sample, "GS705B")
            self.assertNotIn(rows["install"][0], ("stable", "compat"))
        with self.assertRaises(ValueError):
            compatibility.facts(raw.replace("ZB end", ""), "GS705B")

    def test_private_report(self):
        import compatibility
        private = "MY-SECRET-USB"
        with patch.object(installer, "detect", side_effect=ValueError("unauthorized "+private)):
            res = compatibility.inspect_usb(private)
            self.assertNotIn(private, str(res))
            self.assertIn("授权",res["report"])
        raw = ("ZB begin\nZB kernel 5.1-secret\nZB arch armv7l\nZB free 2800\nZB voice factory\n"
               "ZB check install\nZB space 2800 2500 2244\nZB pass stable factory\n"
               "ZB check install-ai\nZB reason MY-SECRET-USB\nZB blocked\nZB end\n")
        with patch.object(installer,"detect",return_value=("adb",private)), patch.object(
                installer,"run",return_value=private+" device model:GS705B"), patch.object(
                installer,"perform",return_value=raw):
            res=compatibility.inspect_usb("1.0")
            self.assertNotIn(private,res["report"])
            self.assertNotIn("secret",res["report"])
            self.assertIn("1.0",res["report"])
            self.assertTrue(res["rows"][0]["allowed"])
            self.assertFalse(res["rows"][1]["allowed"])
        with patch.object(installer,"detect",return_value=("adb",private)), patch.object(
                installer,"run",return_value=private+" device model:OTHER"), patch.object(
                installer,"perform") as action:
            self.assertFalse(compatibility.inspect_usb()["rows"][0]["allowed"])
            action.assert_not_called()

    def test_activation_privacy(self):
        with patch.object(installer, "detect", return_value=("adb", "demo")), patch.object(
                installer, "run", return_value='{"activation_code":"012345","other":"private"}') as adb:
            message = installer.perform("activation", "demo")
            self.assertEqual(adb.call_count, 1)
            self.assertIn("012345", message)
            self.assertNotIn("private", message)
        for value in ('bad','{"activation_code":"012345X"}','{"activated":true,"activation_code":"012345"}'):
            self.assertNotIn("012345", installer.activation_message(value))

    def test_local_page_and_action(self):
        server = start.create()
        self.addCleanup(server.server_close)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        self.addCleanup(server.shutdown)
        url = "http://127.0.0.1:%s" % server.server_port
        page = urllib.request.urlopen(url).read().decode()
        self.assertIn("只装或更新桌面", page)
        self.assertIn("桌面＋小智 AI", page)
        self.assertIn("自动选版", page)
        self.assertIn("v1.2.0-beta.5.4", page)
        self.assertEqual(urllib.request.urlopen(url+"/desk-clock/preview.png").read(8), b"\x89PNG\r\n\x1a\n")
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
