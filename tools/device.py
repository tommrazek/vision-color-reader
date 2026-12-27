"""Read-only preflights and scoped transaction calls for the one qualified layout."""
from datetime import datetime
from pathlib import Path
import re
import secrets

from build import LOCK, M, digest, require
from host import PENDING

HERE = Path(__file__).resolve().parent
MARKER = "/mnt/onboard/.kobo/adb-enabled"
INIT = "/sbin/init.sysvinit"
SELECTOR = "/sbin/vc85-once"
IMAGE = "/vc85.ext4"
RETURN = "/sbin/.vc85-stock"


def script(name):
    return (HERE / (name + ".sh")).read_text()


def expected_layout():
    lines = ["storage-done", "argument rootwait", "argument root=/dev/mmcblk0p10"]
    for p, (name, start, size) in enumerate(LOCK["partitions"], 1):
        lines.append(f"partition mmcblk0p{p} {name} {start} {size} 179:{p} 0")
        if p in (4, 8, 10, 11, 12, 13):
            lines.append(f"link {name} /dev/mmcblk0p{p}")
    for ns in ("1", "self"):
        for fields in ("179:10 / rw,relatime ext4 /dev/root", "179:8 /data/init_bin ro,relatime ext4 /dev/mmcblk0p8",
                       "179:12 /mnt/onboard rw,noatime vfat /dev/mmcblk0p12",
                       "179:13 /mnt/aux rw,relatime ext4 /dev/mmcblk0p13"):
            lines.append("mount " + ns + " " + fields)
    return sorted(lines)


def verify_device(bridge):
    p = LOCK["profile"]
    values = ["0", "5.15", "253009", "938d08ad9cccf9b8d1120540069a0a21311b3a5b",
              p["kernel"], p["build"], p["product"], p["platform"], p["pcb"], p["model"]]
    require([v.strip() for v in bridge.shell(script("identity")).splitlines()] == values,
            "Unsupported board, root privilege, firmware or kernel")
    require(sorted(bridge.shell(script("storage")).splitlines()) == expected_layout(),
            "Partition table, mounts or USB ownership differ")
    require(bridge.shell(script("stored")).splitlines() ==
            ["uboot " + LOCK["uboot"], "bl2 " + LOCK["bl2"], "finished"], "Bootstrap mismatch")
    require(bridge.shell(script("fit")) == "fit-hash " + LOCK["kernel"], "Boot image mismatch")
    hashes = {**LOCK["display"], INIT: LOCK["sysvinit"]}
    lines = bridge.shell("sha256sum " + " ".join(hashes)).splitlines()
    require([x.split() for x in lines] == [[v, k] for k, v in hashes.items()], "Runtime mismatch")
    print("Stock runtime, mounts, 13 partitions, bootloader payloads and kernel image match.")


def check_script(bridge, checks, label):
    result = bridge.shell("\n".join(f"{line} || exit 1" for line in checks) + "\necho verified", 120)
    require(result == "verified", label)


def absent(name):
    return f'[ ! -e "{name}" ] && [ ! -L "{name}" ]'


def state(bridge, info, phase):
    require(phase in ("fresh", "staged", "selected"), "Unknown state")
    selected = phase == "selected"
    checks = [f'[ "$(readlink /proc/1/exe)" = {INIT} ]',
              f'[ "$(readlink /sbin/init)" = {SELECTOR if selected else INIT} ]',
              f'[ "$(readlink {RETURN})" = {INIT} ]' if selected else absent(RETURN),
              '[ -b /dev/loop0 ] && [ ! -e /sys/block/loop0/loop/backing_file ]',
              '[ -w /sbin ] && [ ! -L /sbin ] && [ -w / ]',
              '[ "$(stat -c %u:%g:%a:%s /sbin/init.sysvinit)" = 0:0:755:34752 ]',
              '[ "$(cat /sys/class/block/mmcblk0/size)" = 60735488 ]',
              '[ "$(cat /sys/class/block/mmcblk0/queue/logical_block_size)" = 512 ]',
              '[ "$(cat /sys/class/block/mmcblk0/queue/physical_block_size)" = 512 ]',
              '[ "$(readlink -f /dev/disk/by-partlabel/hwcfg)" = /dev/mmcblk0p6 ]']
    for pos, value in [(512, "485720434f4e4649472076332e38"), (528, "6f1a"), (541, "09"), (603, "0a")]:
        expected = " ".join("%03o" % n for n in bytes.fromhex(value))
        checks.append(f"""[ "$(dd if=/dev/mmcblk0p6 bs=1 skip={pos} count={len(value)//2} 2>/dev/null | od -b | awk 'NF>1 {{$1=""; print substr($0,2)}}')" = "{expected}" ]""")
    for path in ("/.vc85-stage", "/sbin/.vc85-next", "/sbin/.vc85-file", "/r83b.ext4",
                 "/sbin/.vc-init.new", "/.vc-root.new", "/mnt/onboard/.vc85/starting"):
        checks.append(absent(path))
    for name in PENDING:
        checks.append(absent("/mnt/onboard/.kobo/" + name))
    for path, mode, size, key in [(SELECTOR, 500, info["length"], "selector"), (IMAGE, 400, 256*M, "image")]:
        if phase == "fresh":
            checks.append(absent(path))
        else:
            checks += [f'[ -f {path} ] && [ ! -L {path} ]',
                       f'[ "$(stat -c %u:%g:%a:%s:%h {path})" = 0:0:{mode}:{size}:1 ]',
                       f'[ "$(sha256sum {path} | cut -d " " -f1)" = {info[key]} ]']
    check_script(bridge, checks, "Unexpected hardware, startup link, file, pending flag or digest")
    stats = bridge.shell("stat -f -c '%S %b %a %d' /").split()
    require(len(stats) == 4 and all(s.isdigit() for s in stats), "No root filesystem statistics")
    block, total, free, inodes = map(int, stats)
    require(block == 4096 and 900*M <= total * block <= 1024*M and inodes >= 6, "Unexpected root filesystem")
    return free * block


def marker_stamp(bridge, created):
    line = bridge.shell(f'[ -f {MARKER} ] && [ ! -L {MARKER} ] && stat -c "%s %Y %h %i" {MARKER}')
    m = re.fullmatch(r"0 (\d+) 1 ([1-9]\d*)", line)
    offset = datetime.fromtimestamp(created).astimezone().utcoffset().total_seconds()
    require(m and min(abs(int(m[1]) - int(t)) for t in (created, created + offset)) <= 2,
            "Cannot identify the original empty marker")
    return line


def clear_marker(bridge, stamp):
    check_script(bridge, [f'[ -f {MARKER} ] && [ ! -L {MARKER} ]',
                          f"""[ "$(stat -c '%s %Y %h %i' {MARKER})" = "{stamp}" ]""",
                          f"rm {MARKER}", "sync", absent(MARKER)], "Debug marker cleanup incomplete")


def power(bridge, transfer_bytes=0):
    rows = bridge.shell("""awk '$2=="/run" && $3=="tmpfs" && $4 !~ /noexec/ && $4 ~ /^rw,/ {print "ram"}' /proc/mounts
[ -d /run ] && [ ! -L /run ] && [ -w /run ] && [ -x /bin/gzip ] && echo directory
pidof nickel | awk 'NF==1 {print "stock"}'
cat /sys/class/power_supply/bd71827_bat/status
cat /sys/class/power_supply/bd71827_bat/capacity
df -k /run | awk 'END {print $4}'
awk '$1=="MemAvailable:" {print $2}' /proc/meminfo""").splitlines()
    require(len(rows) == 7 and rows[:3] == ["ram", "directory", "stock"], "Expected stock UI and executable tmpfs")
    require(rows[3] in ("Full", "Charging", "Not charging") and 50 <= int(rows[4]) <= 100, "Check charge and cable")
    require(int(rows[5])*1024 > transfer_bytes + 9*M and int(rows[6])*1024 > transfer_bytes + 65*M,
            "Insufficient RAM for staging")


class Payload:
    def __init__(self, bridge, kit, info, install):
        self.bridge, self.kit, self.info = bridge, kit, info
        self.names = ("transaction", "image.gz") if install else ("transaction",)
        self.path = "/run/vc-" + secrets.token_hex(12)
        self.created = False

    def folder(self):
        return [f'd={self.path}', '[ -d "$d" ] && [ ! -L "$d" ]',
                '[ "$(stat -c %u:%a "$d")" = 0:700 ]',
                '[ "$(stat -c %d "$d")" = "$(stat -c %d /run)" ]',
                '[ "$(stat -f -c %T "$d")" = tmpfs ]']

    def verification(self):
        checks = self.folder()
        for name in self.names:
            path = self.path + "/" + name
            checks += [f'[ -f {path} ] && [ ! -L {path} ] && [ "$(stat -c %h {path})" = 1 ]',
                       f'[ "$(sha256sum {path} | cut -d " " -f1)" = {self.info["files"][name]} ]']
        return checks

    def transfer(self):
        power(self.bridge, sum((self.kit / name).stat().st_size for name in self.names))
        check_script(self.bridge, [f"umask 077 && mkdir -m 700 {self.path}"], "Cannot create RAM directory")
        self.created = True
        for name in self.names:
            dest = self.path + "/" + name
            check_script(self.bridge, self.folder() + [absent(dest)], "Unexpected RAM path")
            require(digest(self.kit / name) == self.info["files"][name], "Local kit changed")
            self.bridge.push(self.kit / name, dest)
        check_script(self.bridge, self.verification() + ['chmod 500 "$d/transaction"'], "Transfer failed verification")

    def issue(self, phase):
        command = {"stage": '/bin/gzip -dc "$d/image.gz" | "$d/transaction" stage',
                   "arm": '"$d/transaction" arm', "remove": '"$d/transaction" remove'}[phase]
        prefix = "".join(line + " || exit 1\n" for line in self.verification())
        result = self.bridge.shell(prefix + command + " || exit 1\necho complete", 240)
        match = re.fullmatch(r"VC85 " + phase + r" verified (\d+)!\ncomplete", result)
        require(match and int(match[1]) >= 32*M, "Unconfirmed system write. Stop and inspect before restart.")

    def clean(self):
        if self.created:
            checks = self.folder() + [f'rm -f "$d/{name}"' for name in self.names] + ['rmdir "$d"']
            check_script(self.bridge, checks, "RAM cleanup failed")
