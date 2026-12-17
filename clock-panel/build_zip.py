"""Build the public USB installer from tracked sources and the pinned clock build."""
from pathlib import Path
import sys
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED
from installer import HERE, FILENAME

if __name__ == "__main__":
    with ZipFile(sys.argv[1], "w", compression=ZIP_DEFLATED) as archive:
        for name in ("start.cmd", "start.command", "start.py", "index.html", "installer.py", "device.sh"):
            info = ZipInfo.from_file(HERE / name, "clock-panel/" + name)
            if name == "start.command":
                info.create_system = 3
                info.external_attr = 0o100755 << 16
            archive.writestr(info, (HERE / name).read_bytes(), compress_type=ZIP_DEFLATED)
        archive.write(HERE.parent / "factory-home/releases" / FILENAME, "clock-panel/" + FILENAME)
        start = HERE.parent / "factory-home/standalone-clock/start-desk.sh"
        archive.write(start.with_name("guard"), "clock-panel/guard.compat")
        archive.writestr("clock-panel/start-desk.sh", start.read_bytes().replace(b"\r\n", b"\n"))
