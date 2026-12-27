"""Exercise the BusyBox script against temporary files, never a device."""
import os
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

here = Path(__file__).resolve().parent
shell = (Path(os.environ['ProgramFiles'])/'Git/bin/bash.exe') if os.name == 'nt' else 'bash'
with tempfile.TemporaryDirectory() as folder:
    root = Path(folder)
    pkg = root/'flash/desk-clock-standalone'
    state = root/'flash/.desk-info-panel-v1'
    runtime = root/'running'
    state.mkdir(parents=True)
    with zipfile.ZipFile(sys.argv[1]) as payload:
        assert payload.testzip() is None
        payload.extractall(root)
    with zipfile.ZipFile(here.parent/'releases/desk-clock-standalone-2026.11.29.zip') as z:
        z.extractall(pkg)
    shutil.copytree(pkg, runtime)
    (runtime/'accepted').touch()
    (runtime/'maps').write_text('/tmp/desk-clock-canary-20261123/libclockcard.so\n')
    (state/'managed').write_bytes(b'hook\n')
    marker = pkg/'.desk-info-panel'
    marker.write_bytes(b'compat\n')
    boot = pkg/'start-desk.sh'
    original = (here.parent/'standalone-clock/start-desk.sh').read_bytes()
    boot.write_bytes(original)
    device = (here.parents[1]/'clock-panel/device.sh').read_text(encoding='utf8')
    (root/'flash/test.sh').write_bytes((device.split("line='")[1].split("'")[0]+'\n').encode())
    addon = root/'clock-faces/addon.sh'
    text = addon.read_text(encoding='utf8')
    text = text.replace('root=/var/upgrade','root=../flash').replace(
        'runtime=/tmp/desk-clock-canary-20261123','runtime=../running').replace(
        'lock=/tmp/.desk-info-panel-lock','lock=../lock').replace(
        '/proc/$(pidof launcher)/maps','../running/maps')
    text = text.replace('set -eu','set -eu\npidof(){ if [ "$1" != desk-web ]; then echo 5; fi; }\ndf(){ echo mock 8192 1024 7168 12% flash; }')
    addon.write_bytes(text.encode())

    def run(action, expected):
        res = subprocess.run([shell, 'clock-faces/addon.sh', action], cwd=root,
                             capture_output=True, encoding='utf8', errors='replace')
        assert expected in res.stdout + res.stderr, (res.stdout, res.stderr)
        assert (res.returncode == 0) == (expected == 'Done.')
        print(action, expected)

    run('install', 'Requires the managed')
    assert boot.read_bytes() == original
    marker.write_bytes(b'stable\n')
    (runtime/'libclockcard.so').write_bytes(b'wrong')
    run('install', 'Running clock mismatch')
    assert boot.read_bytes() == original
    shutil.copyfile(pkg/'libclockcard.so', runtime/'libclockcard.so')
    run('install', 'Done.')
    assert boot.read_bytes() == (addon.parent/'start_desk.sh').read_bytes()
    assert (root/'flash/desk-mobile/pre-mobile.sh').read_bytes() == original
    run('install', 'Unexpected file')
    run('restore', 'Done.')
    assert boot.read_bytes() == original
    assert (root/'flash/desk-mobile.saved/desk-web').is_file()
