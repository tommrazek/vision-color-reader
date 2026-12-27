"""Guided, local-only installation for one Vision Color configuration."""
import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess as sp
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build
from build import M, digest, external, require
import device
import host


def confirm(word, description):
    print("\n" + description)
    require(input("Type " + word + " to proceed, or press Enter to stop: ").strip() == word, "Stopped by user")


def kit_info(kit, receipt):
    require(kit.is_dir() and kit.stat().st_uid == os.getuid() and not kit.stat().st_mode & 0o077,
            "Use your original, owner-only kit directory")
    for name in ("kit.json", "transaction", "image.gz"):
        p = kit / name
        require(p.is_file() and not p.is_symlink() and p.stat().st_nlink == 1, "Invalid local kit file")
    manifest = kit / "kit.json"
    require(re.fullmatch("[a-f0-9]{64}", receipt) and digest(manifest) == receipt,
            "Use the receipt printed by your local prepare step")
    data = json.loads(manifest.read_text())
    require(data["lock"] == digest(build.ROOT / "sources.lock.json") and
            re.fullmatch("VC-[0-9A-F]{12}", data["build"]), "Kit does not match this checkout")
    for name in ("transaction", "image.gz"):
        require(digest(kit / name) == data["files"][name], "Local kit file changed")
    for key in ("selector", "image"):
        require(re.fullmatch("[a-f0-9]{64}", data[key]), "Malformed digest")
    require(type(data["length"]) is int and 1024 < data["length"] <= 65536 and
            type(data["cost"]) is int and 0 < data["cost"] <= 130*M, "Invalid payload sizes")
    return data


class Session:
    def __init__(self, args):
        self.kit = external(args.kit)
        self.volume = Path(os.path.abspath(args.volume))
        self.info = kit_info(self.kit, args.receipt)
        self.action = args.action
        self.journal = self.kit / "active-session.jsonl"
        self.created = None
        self.stamp = None

    def log(self, phase, **fields):
        record = {"phase": phase, "time": int(time.time()), **fields}
        with self.journal.open("x" if phase == "start" else "a") as f:
            f.write(json.dumps(record) + "\n")
            f.flush()
            os.fsync(f.fileno())
        print(phase, flush=True)

    def enroll(self):
        require(not os.path.lexists(self.journal), "Interrupted session. Read the journal and recovery section first.")
        confirm("READY", "Start in stock My Books with Wi-Fi off, at least 50% charge and no other debugging devices. "
                "Connect directly, choose normal file transfer, and leave the cable in place.")
        serial, version, marker, eject = host.mounted(self.volume)
        require(not self.kit.is_relative_to(self.volume) and not build.ROOT.is_relative_to(self.volume),
                "Run from local storage only")
        if self.action == "install":
            for folder in (".vc85", ".vc91", ".vision-color"):
                require(not os.path.lexists(self.volume / folder), "Existing reader setup. No upgrades or replacements.")
        confirm("DEBUG", "USB matches model 390, version 5.15.253009. An empty .kobo/adb-enabled file can "
                "grant root without pairing until removed and restarted. Keep this reader on this computer only. "
                "This step writes the empty file and ejects the drive.")
        require(host.mounted(self.volume) == (serial, version, marker, eject), "Storage changed")
        self.log("start", device=sha256(serial.encode()).hexdigest(), version=version, action=self.action)
        with marker.open("xb") as f:
            os.fsync(f.fileno())
        st = marker.lstat()
        require(stat.S_ISREG(st.st_mode) and st.st_size == 0 and st.st_nlink == 1, "Marker changed")
        self.created = int(st.st_mtime)
        self.log("marker-created", mtime=self.created)
        host.unmount(self.volume, eject)
        confirm("STOCK", "Drive ejected. Unplug, wait for My Books, then power fully off and back on using only Power. "
                "Leave both page keys released. When My Books returns, reconnect and DISMISS file transfer. "
                "Stop at any warning, update or pairing prompt.")
        return host.Bridge(serial, self.volume)

    def modify(self, bridge, payload):
        install = self.action == "install"
        device.verify_device(bridge)
        self.stamp = device.marker_stamp(bridge, self.created)
        start = "fresh" if install else "staged"
        free = device.state(bridge, self.info, start)
        if install:
            require(free >= self.info["cost"] + 33*M, "Insufficient system space")
        payload.transfer()
        print("Verified in RAM. Free system space is", free // M, "MiB.")
        if install:
            confirm("STAGE", "Write the verified sparse image and selector as new files on system_a (p10). "
                    "Stock remains selected. Do not disconnect or interrupt the write.")
            self.phase(bridge, payload, "stage", "fresh", "staged")
            confirm("ACTIVATE", "The installed files match. Select Zen for the next start and create a stock "
                    "return link. If you stop now, these files remain inactive and can be removed with this kit.")
            self.phase(bridge, payload, "arm", "staged", "selected")
        else:
            confirm("REMOVE", "Stock is selected. Delete only the matching inactive image and selector on p10. "
                    "Books and user settings stay on the reader.")
            self.phase(bridge, payload, "remove", "staged", "fresh")

    def phase(self, bridge, payload, phase, before, after):
        device.verify_device(bridge)
        require(self.stamp == device.marker_stamp(bridge, self.created), "Debugging marker changed")
        free = device.state(bridge, self.info, before)
        require(phase != "stage" or free >= self.info["cost"] + 33*M, "Insufficient reserve")
        device.power(bridge)
        self.log(phase + "-requested")
        payload.issue(phase)
        free = device.state(bridge, self.info, after)
        require(free >= 32*M, "Insufficient remaining system capacity")
        device.verify_device(bridge)
        self.log(phase + "-verified", free=free)

    def run(self):
        print("EXPERIMENTAL", self.action, self.info["build"])
        print("Proceed at your own risk. Recovery can erase all content and a startup failure could require service.")
        bridge = self.enroll()
        payload = device.Payload(bridge, self.kit, self.info, self.action == "install")
        bridge.start()
        try:
            self.log("server-open", port=bridge.port, ram=payload.path)
            bridge.link()
            try:
                self.modify(bridge, payload)
            finally:
                try:
                    payload.clean()
                finally:
                    if self.stamp:
                        device.clear_marker(bridge, self.stamp)
                        self.log("marker-removed")
        finally:
            bridge.close()
            self.log("server-closed")
        self.log("complete")
        self.journal.rename(self.kit / ("session-" + str(time.time_ns()) + ".jsonl"))
        target = "Zen or your last book" if self.action == "install" else "stock My Books"
        print("Verified. Unplug. Power fully off and start once with both page keys released.")
        print("Expect " + target + ". Stop at any unexpected screen. Do not repeat the installation.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="action", required=True)
    prep = commands.add_parser("prepare", help="Build a private kit without contacting a reader")
    prep.add_argument("inputs", type=Path)
    prep.add_argument("kit", type=Path)
    prep.add_argument("--screens", type=Path, help="Trusted local directory with optional screen overrides")
    for action, description in (("install", "Fresh stock only"), ("remove", "Matching inactive installation only")):
        task = commands.add_parser(action, help=description)
        task.add_argument("kit", type=Path)
        task.add_argument("--receipt", required=True, help="SHA-256 saved when you built this kit")
        task.add_argument("--volume", type=Path, default="/Volumes/eReader" if host.MAC else None, required=not host.MAC)
    if len(sys.argv) < 2:
        parser.print_help()
        return
    args = parser.parse_args()
    require(sys.version_info >= (3, 11) and os.geteuid() != 0, "Use Python 3.11+ as an ordinary user")
    require(host.MAC or sys.platform.startswith("linux"), "macOS or Linux only")
    os.umask(0o077)
    if args.action == "prepare":
        build.prepare(args.inputs, args.kit, args.screens)
        return
    require(sys.stdin.isatty() and sys.stdout.isatty(), "Interactive terminal required")
    for tool in (["adb"] if host.MAC else ["adb", "findmnt", "udisksctl"]):
        require(shutil.which(tool), "Missing " + tool)
    require("Version 37.0.1" in build.output("adb", "version"), "Use Android platform-tools 37.0.1")
    session = Session(args)
    try:
        session.run()
    finally:
        if os.path.lexists(session.journal):
            print("STOP. Read", session.journal, "and the README recovery section. Do not repeat a write. "
                  "Keep USB on this computer only. Root debugging may still be enabled.", file=sys.stderr)


if __name__ == "__main__":
    try:
        main()
    except (sp.SubprocessError, KeyboardInterrupt, EOFError) as error:
        sys.exit("Stopped (" + type(error).__name__ + "). Check the last confirmed step.")
    except (OSError, ValueError, KeyError, TypeError) as error:
        sys.exit("Stopped: " + str(error))
