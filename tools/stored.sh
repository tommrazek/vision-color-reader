# Read-only. Only two firmware extents, with labels and headers checked first.
# USB identity, installed version, namespace mounts and full layout checked by caller.
stop() { echo "withheld $1"; exit 0; }
a=/dev/mmcblk0p2
b=/dev/mmcblk0boot0
u=/sys/class/block/mmcblk0p2
v=/sys/class/block/mmcblk0boot0
[ -b "$a" ] && [ -b "$b" ] || stop block
[ "$(readlink -f /dev/disk/by-partlabel/UBOOT)" = "$a" ] || stop target
[ "$(cat "$u/start")" = 2048 ] && [ "$(cat "$u/size")" = 2048 ] || stop size
[ "$(sed -n 's/^PARTNAME=//p' "$u/uevent")" = UBOOT ] && [ "$(cat "$u/dev")" = 179:2 ] || stop label
[ "$(sed -n 's/^DEVNAME=//p' "$v/uevent")" = mmcblk0boot0 ] || stop label
[ "$(cat "$v/ro")" = 1 ] && [ "$(cat "$v/force_ro")" = 1 ] || stop protection
n=$(cat "$v/size")
[ "$n" -ge 450 ] && [ "$n" -le 65536 ] || stop size
for d in "$u" "$v"; do
    [ -d "$d/holders" ] || stop holders
    held=$(ls -A "$d/holders") || stop holders
    [ -z "$held" ] || stop busy
    dev=$(cat "$d/dev") || stop device
    case "$dev" in 179:[0-9]*) ;; *) stop device ;; esac
    for f in /proc/1/mountinfo /proc/self/mountinfo; do
        awk -v n="$dev" '$3==n {used=1} END{if(!NR || used)exit 1}' "$f" || stop mounted
    done
done
[ "$(printf ABC | dd bs=2 count=1 2>/dev/null)" = AB ] || stop count
header() { dd if="$1" bs=8 count=1 2>/dev/null | sha256sum | awk '{print $1}'; }
[ "$(header "$a")" = 1be655486b5f431f24ecdae35772c973c8e1e28a00d0222416cf7ecdda2d2aa5 ] || stop uboot-header
[ "$(header "$b")" = 3d0d0a34401912f10b8fff713117ee2ea2dc47245801276ce5a1d8dc9a970e49 ] || stop bl2-header
# The final partial sector is included only up to the exact FIT length.
{
    dd bs=512 count=766 2>/dev/null && dd bs=50 count=1 2>/dev/null
} < "$a" | sha256sum | awk '{print "uboot",$1}'
dd if="$b" bs=512 count=450 2>/dev/null | sha256sum | awk '{print "bl2",$1}'
echo finished
