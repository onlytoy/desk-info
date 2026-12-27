"""Pin the tested launcher and pack the faces runtime for a single USB transaction."""
import argparse
import hashlib
from pathlib import Path
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1] / "factory-home"
RELEASES = ROOT / "releases"
FACES = ROOT / "clock-faces"
RUNTIME = "desk-clock-runtime-1.2.0-beta.2.zip"


def require(path, digest):
    if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
        raise ValueError(f"Unexpected input: {path}")
    return path


def build(zig, out):
    base = require(RELEASES / "desk-clock-standalone-2026.11.29.zip",
                   "90965c81d674308e3bdd06c148fcf0ef5747405fb8d68bae03a7dd8797caf2c3")
    compat = require(ROOT / "standalone-clock/guard",
                     "119fad7ab367628a670a8742a4494d4cb2c1931c61399267979c744cddc8d64e")
    with zipfile.ZipFile(base) as z:
        files = {f: z.read(f) for f in "guard run-launcher launcher launcher.res launcher_zh_CN.str control".split()}
    files["guard.compat"] = compat.read_bytes()
    for f in ("mobile.gz", "weather.gz", "index.html"):
        files[f] = (FACES / f).read_bytes()
    with tempfile.TemporaryDirectory() as tmp:
        web = Path(tmp) / "desk-web"
        subprocess.run([zig, "cc", "-target", "arm-linux-musleabihf", "-mcpu=cortex_a5",
                        "-DCLOCK_USB", "-Os", "-s", "-static", "-Wall", "-Wextra", "-o",
                        web, "server.c"], cwd=FACES, check=True)
        files["desk-web"] = web.read_bytes()
    with zipfile.ZipFile(out, "w") as z:
        for name, data in files.items():
            z.writestr(zipfile.ZipInfo(name), data, zipfile.ZIP_DEFLATED)
    print(out, hashlib.sha256(out.read_bytes()).hexdigest())


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--zig", required=True, type=Path)
    parser.add_argument("--out", default=RELEASES / RUNTIME, type=Path)
    args = parser.parse_args()
    build(args.zig.resolve(), args.out)
