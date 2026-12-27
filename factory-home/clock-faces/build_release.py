"""Build the optional faces extension alongside the unchanged USB installer."""
import argparse
import gzip
import hashlib
from pathlib import Path
import re
import shutil
import subprocess
import sys
import zipfile

HERE = Path(__file__).resolve().parent
PAYLOAD = ("mobile.gz", "weather.gz", "desk-web", "index.html", "start_desk.sh")
NAME = "desk-clock-faces-v1.2.0-beta.1"

def md(data):
    return hashlib.md5(data).hexdigest()

def package(output):
    files = {f: (HERE / f).read_bytes() for f in PAYLOAD}
    boot = files["start_desk.sh"].decode().replace("\r\n", "\n")
    hashes = [md(files[f]) for f in ("mobile.gz", "desk-web", "index.html")]
    hashes.extend(md(gzip.decompress(files[f])) for f in ("mobile.gz", "weather.gz"))
    if len(re.findall(r"\b[0-9a-f]{32}\b", boot)) != len(hashes):
        raise ValueError("Unexpected boot script checksum count")
    values = iter(hashes)
    files["start_desk.sh"] = re.sub(r"\b[0-9a-f]{32}\b", lambda _: next(values), boot).encode()
    files["MD5SUMS"] = "".join(f"{md(v)}  {k}\n" for k, v in files.items()).encode()
    for f in ("addon.sh", "INSTALL.md"):
        files[f] = (HERE / f).read_text(encoding="utf8").encode()
    out = output / (NAME + ".zip")
    with zipfile.ZipFile(out, "w") as z:
        for name, blob in files.items():
            z.writestr(zipfile.ZipInfo("clock-faces/" + name), blob, zipfile.ZIP_DEFLATED)
    digest = hashlib.sha256(out.read_bytes()).hexdigest()
    out.with_suffix(".zip.sha256").write_bytes(f"{digest}  {out.name}\n".encode())
    print(out, digest)

def build():
    parser = argparse.ArgumentParser()
    for arg in ("zig", "resource", "nunito", "assistant", "out"):
        parser.add_argument("--" + arg, type=Path, required=True)
    opts = parser.parse_args()
    zig, out = opts.zig.resolve(), opts.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(opts.nunito, out / "Nunito.ttf")
    for tool, args in [
        ("make_weather", [zig, opts.assistant.resolve()]),
        ("scenes", []),
        ("build_trial", [zig, opts.resource.resolve()]),
        ("webdata", []),
    ]:
        subprocess.run([sys.executable, HERE / (tool + ".py"), out, *args], check=True)
    subprocess.run([zig, "cc", "-target", "arm-linux-musleabihf", "-mcpu=cortex_a5",
                    "-Os", "-s", "-static", "-Wall", "-Wextra", "-o", "desk-web", "server.c"],
                   cwd=HERE, check=True)
    package(out)

if __name__ == "__main__":
    build()
