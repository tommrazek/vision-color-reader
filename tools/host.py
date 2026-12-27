"""Restrict a session to a single stock reader and the same physical USB identity."""
from hashlib import sha256
from pathlib import Path
import json
import os
import plistlib
import re
import socket
import subprocess as sp
import sys

from build import require, output

MAC = sys.platform == "darwin"
ADB = (255, 66, 1)
STORAGE = (8, 6, 80)
PRODUCT = (0x2237, 0x4237)
SIZE = 27726447104
PENDING = ("KoboRoot.tgz update.tar update upgrade upgrade.zip upgrade.tar manifest.md5sum "
           "eou-enabled SOFT_RESET FACTORY_RESET recovery update.tgz update.zip update.tar.gz").split()


def plist(*args):
    return plistlib.loads(sp.check_output(args, timeout=15))


def mac_devices():
    tree = plist("/usr/sbin/ioreg", "-a", "-r", "-c", "IOUSBHostDevice", "-d", "2", "-l", "-w0")
    for d in [tree] if isinstance(tree, dict) else tree:
        interfaces = [(i["bInterfaceClass"], i.get("bInterfaceSubClass"), i.get("bInterfaceProtocol"))
                      for i in d.get("IORegistryEntryChildren", []) if "bInterfaceClass" in i]
        yield ((d.get("idVendor"), d.get("idProduct")), d.get("USB Product Name"),
               d.get("USB Serial Number"), interfaces, None)


def linux_devices():
    for d in Path("/sys/bus/usb/devices").iterdir():
        if not (d / "idVendor").is_file():
            continue
        def read(name):
            return (d / name).read_text().strip() if (d / name).is_file() else ""
        ids = (int(read("idVendor"), 16), int(read("idProduct"), 16))
        interfaces = [tuple(int((i / ("bInterface" + k)).read_text(), 16)
                            for k in ("Class", "SubClass", "Protocol"))
                      for i in d.glob(d.name + ":*") if (i / "bInterfaceClass").exists()]
        yield ids, read("product"), read("serial"), interfaces, d.resolve()


def usb(debug=False, expected=None):
    devices = list(mac_devices() if MAC else linux_devices())
    readers = [r for r in devices if r[0] == PRODUCT]
    require(len(readers) == 1, "Connect exactly one supported USB reader")
    _, name, serial, interfaces, parent = readers[0]
    require(name == "eReader-5.15.253009" and serial and re.fullmatch(r"[a-zA-Z0-9._-]+", serial),
            "Wrong stock USB product or missing serial")
    require(expected is None or serial == expected, "USB identity changed")
    require(sum(d[3].count(ADB) for d in devices) == int(debug), "Unexpected USB debugging interfaces")
    require((ADB in interfaces and set(interfaces) <= {STORAGE, ADB}) if debug else interfaces == [STORAGE],
            "Unexpected reader interfaces")
    return serial, parent


def mounted(volume, allow_marker=False, expected=None):
    serial, parent = usb(expected=expected)
    require(volume.is_mount() and volume.resolve() == volume and volume != Path("/"), "Invalid mount point")
    if MAC:
        info = plist("/usr/sbin/diskutil", "info", "-plist", volume)
        device = info["DeviceIdentifier"]
        require(info["MountPoint"] == str(volume) and info["BusProtocol"] == "USB" and
                info["Size"] == SIZE and not info["Internal"] and info["FilesystemType"] == "msdos"
                and re.fullmatch(r"disk[0-9]+(?:s[0-9]+)?", device), "Unexpected USB volume")
        eject = ["/usr/sbin/diskutil", "eject", "/dev/" + device]
    else:
        entries = json.loads(output("findmnt", "-J", "-T", volume, "-o", "TARGET,SOURCE,FSTYPE"))["filesystems"]
        require(len(entries) == 1 and entries[0]["target"] == str(volume)
                and entries[0]["fstype"] == "vfat", "Expected one FAT volume")
        dev = volume.stat().st_dev
        node = Path(f"/sys/dev/block/{os.major(dev)}:{os.minor(dev)}").resolve(strict=True)
        device = entries[0]["source"]
        require(parent in node.parents and int((node / "size").read_text()) * 512 == SIZE and
                device == "/dev/" + node.name and Path(device).stat().st_rdev == dev, "Wrong USB disk")
        eject = ["udisksctl", "unmount", "-b", device, "--no-user-interaction"]
    base = volume / ".kobo"
    version = base / "version"
    require(base.is_dir() and not base.is_symlink() and version.is_file() and not version.is_symlink()
            and version.stat().st_size < 1024, "Missing stock firmware identity")
    raw = version.read_bytes()
    fields = raw.decode().strip().split(",")
    require(len(fields) == 6 and fields[1:3] == ["4.9.77", "5.15.253009"] and fields[-1].endswith("390"),
            "Unsupported firmware, kernel or model")
    require(not any(os.path.lexists(base / name) for name in PENDING), "Pending update, reset or network flag")
    marker = base / "adb-enabled"
    require(allow_marker or not os.path.lexists(marker), "Debugging marker already exists")
    return serial, sha256(raw).hexdigest(), marker, eject


def unmount(volume, eject):
    sp.run(eject, timeout=60, check=True)
    require(not volume.is_mount(), "Still mounted. Do not unplug.")


class Bridge:
    def __init__(self, serial, volume):
        self.serial, self.volume = serial, volume
        self.env = {k: v for k, v in os.environ.items() if not k.startswith(("ADB_", "ANDROID_"))}
        self.env.update(ADB_MDNS_AUTO_CONNECT="0", ADB_MDNS_OPENSCREEN="0", ADB_MDNS="0")
        with socket.socket() as sock:
            sock.bind(("127.0.0.1", 0))
            self.port = str(sock.getsockname()[1])

    def adb(self, *args, timeout=25):
        result = sp.run(["adb", "-P", self.port, *args], env=self.env, timeout=timeout, capture_output=True)
        require(not result.returncode, "ADB command failed. Do not retry system writes.")
        return result.stdout.decode().strip()

    def start(self):
        usb(True, self.serial)
        require(not self.volume.is_mount(), "Dismiss file transfer first")
        self.adb("--one-device", self.serial, "start-server")

    def close(self):
        self.adb("kill-server")

    def link(self):
        usb(True, self.serial)
        require(not self.volume.is_mount(), "Storage is still mounted")
        entries = [line.split() for line in self.adb("devices").splitlines()[1:] if line.strip()]
        require(len(entries) == 1 and entries[0][:2] == [self.serial, "device"], "No unique connected reader")

    def shell(self, command, timeout=60):
        self.link()
        return self.adb("-s", self.serial, "exec-out", command, timeout=timeout)

    def push(self, path, dest):
        self.link()
        self.adb("-s", self.serial, "push", path, dest, timeout=180)
