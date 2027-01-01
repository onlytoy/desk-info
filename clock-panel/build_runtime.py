"""Pin the tested launcher and pack the faces runtime for a single USB transaction."""
import argparse
import tarfile
import hashlib
from pathlib import Path
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1] / "factory-home"
RELEASES = ROOT / "releases"
RUNTIME = "desk-clock-runtime-1.2.0-beta.5.3.zip"


def require(path, digest):
    if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
        raise ValueError(f"Unexpected input: {path}")
    return path


# Only these public, reviewed artifacts may be taken from a development tree.
APP = {'mobile.gz': '8bd2be438178b7d82c78643acaaa0bd17d23eeeedd064609046bd32160228329',
       'weather.gz': 'fcce5305da766144ec6337e2d441b60c98073cf53b11cd4c2f8581255c9cf677',
       'desk-musicd': 'b4b7d07d0c6f59cacfa84b4a683d0263d09444b1af9380cdb6045b0380c86a49',
       'index.html': '1225630311828a432895d230770506b89f8cf25b31a9291418ed57ca3c41a5ef',
       'pods.tgz': 'dbf38c0f6f2d18219721d1385692d1713f3f717e4fe70b9eb71d8ee60085187c'}
VOICE = "xiaozhi-voice-4.0.7-desk5.zip"

def pack_voice(voice):
    original = require(RELEASES / "xiaozhi-voice-4.1.5.zip",
                       "9239d9104d6f290756aa9c58647b9ed8bba9771f61d6ba1666c7ce14145c20de")
    with zipfile.ZipFile(original) as z:
        license_text = z.read("XIAOZHI-LICENSE.txt")
    binary = require(voice, "486658a5cda5d9a01c3e0d9527140bcf3270421fd1063063edddf8f0e1181209")
    output = RELEASES / VOICE
    with zipfile.ZipFile(output, "w") as z:
        for name, data in [("sair", binary.read_bytes()), ("XIAOZHI-LICENSE.txt", license_text)]:
            z.writestr(zipfile.ZipInfo(name), data, zipfile.ZIP_DEFLATED)
    print(output, hashlib.sha256(output.read_bytes()).hexdigest())


def build(zig, out, faces):
    base = require(RELEASES / "desk-clock-standalone-2026.11.29.zip",
                   "90965c81d674308e3bdd06c148fcf0ef5747405fb8d68bae03a7dd8797caf2c3")
    compat = require(ROOT / "standalone-clock/guard",
                     "119fad7ab367628a670a8742a4494d4cb2c1931c61399267979c744cddc8d64e")
    with zipfile.ZipFile(base) as z:
        files = {f: z.read(f) for f in "guard run-launcher launcher launcher.res launcher_zh_CN.str control".split()}
    files["guard.compat"] = compat.read_bytes()
    for f, digest in APP.items():
        files[f] = require(faces / f, digest).read_bytes()
    allowed = {"ca.pem", "podsync", "font.bin"} | {"ep%02d" % i for i in range(10)}
    with tarfile.open(faces / "pods.tgz", "r:gz") as pods:
        if sorted(pods.getnames()) != sorted(allowed) or not all(p.isfile() for p in pods):
            raise ValueError("Unexpected podcast files")
        files["PODS"] = "".join(
            f"{hashlib.md5(pods.extractfile(f).read()).hexdigest()}  {f}\n"
            for f in sorted(allowed)
        ).encode("ascii")
    with tempfile.TemporaryDirectory() as tmp:
        web = Path(tmp) / "desk-web"
        subprocess.run([zig, "cc", "-target", "arm-linux-musleabihf", "-mcpu=cortex_a5",
                        "-DCLOCK_USB", "-Os", "-s", "-static", "-Wall", "-Wextra", "-o",
                        web, "server.c"], cwd=faces, check=True)
        files["desk-web"] = web.read_bytes()
        if b"/var/upgrade/desk-clock-standalone/index.html" not in files["desk-web"]:
            raise ValueError("A CLOCK_USB build of desk-web is required")
    with zipfile.ZipFile(out, "w") as z:
        for name, data in files.items():
            z.writestr(zipfile.ZipInfo(name), data, zipfile.ZIP_DEFLATED)
    print(out, hashlib.sha256(out.read_bytes()).hexdigest())


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--zig", required=True, type=Path)
    parser.add_argument("--out", default=RELEASES / RUNTIME, type=Path)
    parser.add_argument("--mobile", type=Path, required=True, help="Reviewed mobile source and built assets")
    parser.add_argument("--voice", type=Path, help="Repack the approved desk5 binary")
    args = parser.parse_args()
    build(args.zig.resolve(), args.out, args.mobile.resolve())
    if args.voice:
        pack_voice(args.voice)
