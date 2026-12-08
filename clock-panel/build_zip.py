"""Build the public USB installer from tracked sources and the pinned clock build."""
from pathlib import Path
import sys
from zipfile import ZipFile, ZIP_DEFLATED
from installer import HERE, FILENAME

if __name__ == "__main__":
    with ZipFile(sys.argv[1], "w", compression=ZIP_DEFLATED) as archive:
        for name in ("start.cmd", "start.command", "start.py", "index.html", "installer.py", "device.sh"):
            archive.write(HERE / name, "clock-panel/" + name)
        archive.write(HERE.parent / "factory-home/releases" / FILENAME, "clock-panel/" + FILENAME)
        archive.write(HERE.parent / "factory-home/standalone-clock/start-desk.sh", "clock-panel/start-desk.sh")
