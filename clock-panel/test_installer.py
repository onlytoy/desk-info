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
        self.hook.write_text(self.before.replace("/var/upgrade", str(self.root)))
        for name in ("xwebd", "boot_watchdog.sh"):
            (self.root / name).touch(mode=0o755)
        self.script = self.base / "device.sh"
        source = (installer.HERE / "device.sh").read_text()
        # Redirect device paths to a temporary filesystem. No ADB or robot needed.
        for path in ["/tmp/", "/var/upgrade", "/usr/bin/launcher", "/usr/local/resource"]:
            source = source.replace(path, str(self.base) + path)
        self.script.write_text(source)
        binaries = self.base / "bin"
        binaries.mkdir()
        commands = {
            "df": "echo 'fs 10000 100 9900 1% /var/upgrade'",
            "sync": "exit 0",
            "md5sum": """case "$1" in
*/usr/bin/launcher) echo '53896a492dba21bf0e6471239eb78777  launcher';;
*/s800480_style_1/launcher.res) echo 'a94a465260f88f822f66dacc2e83e6c2  launcher.res';;
*/s800480_style_1/launcher_zh_CN.str) echo '2c0c765b4d7d8ae1563106dce0e3cb83  strings';;
*) exec """ + shutil.which("md5sum") + ' "$@";;\nesac',
        }
        for name, body in commands.items():
            file = binaries / name
            file.write_text("#!/bin/sh\n" + body + "\n")
            file.chmod(0o755)
        self.env = dict(os.environ, PATH=str(binaries) + os.pathsep + os.environ["PATH"])

    def action(self, name, ok=True):
        r = subprocess.run(["sh", str(self.script), name, str(self.stage)], env=self.env,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        self.assertEqual(r.returncode == 0, ok, r.stdout)
        return r.stdout

    def test_first_install_update_and_restore(self):
        old = self.hook.read_text()
        self.action("install")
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
        (self.stage / "guard").write_bytes(b"invalid")
        self.action("install", ok=False)
        self.assertFalse(self.package.exists())
        self.assertFalse((self.state / "baseline").exists())
        self.hook.write_text("#!/bin/sh\nexit 0\n")
        self.assertIn("自定义", self.action("install", ok=False))
        self.assertFalse(self.package.exists())

    def test_refuse_wrong_firmware_and_swapped_usb(self):
        (self.base / "bin/md5sum").write_text("#!/bin/sh\necho unexpected\n")
        self.assertIn("不匹配", self.action("install", ok=False))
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
