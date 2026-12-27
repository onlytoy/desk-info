"""Build the complete USB installer from the tracked runtime, with no network access."""
import hashlib
from pathlib import Path
import sys
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

from installer import HERE, FILENAME, ARCHIVE_SHA


def build(output):
    clock = HERE.parent / "factory-home"
    runtime = (clock / "releases" / FILENAME).read_bytes()
    if hashlib.sha256(runtime).hexdigest() != ARCHIVE_SHA:
        raise ValueError("时钟运行包校验失败")
    files = {FILENAME: runtime, "preview.png": (clock / "clock-faces/images/live-space.png").read_bytes()}
    for f in ("start.cmd", "start.command", "start.py", "index.html", "installer.py",
              "device.sh", "start-desk.sh", "README.md"):
        text = (HERE / f).read_text(encoding="utf8")
        if f == "README.md":
            text = text.replace("../factory-home/clock-faces/images/live-space.png", "preview.png")
        files[f] = (text.replace("\n", "\r\n") if f.endswith(".cmd") else text).encode("utf8")
    with ZipFile(output, "w") as archive:
        for name, blob in files.items():
            info = ZipInfo("clock-panel/" + name)
            info.create_system = 3
            info.external_attr = (0o100755 if name == "start.command" else 0o100644) << 16
            archive.writestr(info, blob, compress_type=ZIP_DEFLATED)
    sha = hashlib.sha256(output.read_bytes()).hexdigest()
    output.with_suffix(".zip.sha256").write_bytes(f"{sha}  {output.name}\n".encode())
    print(output, sha)


if __name__ == "__main__":
    build(Path(sys.argv[1]))
