# The caller verifies the same firmware, direct root and single boot_a label.
# Different stages identify an unmet prerequisite without exporting the contents.
blocked() { echo "fit-blocked $1"; exit 0; }
boot=/dev/mmcblk0p4
sys=/sys/class/block/mmcblk0p4
[ -b "$boot" ] || blocked block
[ "$(readlink -f /dev/disk/by-partlabel/boot_a)" = "$boot" ] || blocked target
[ ! -e /dev/disk/by-partlabel/boot_b ] || blocked alternate
[ "$(cat "$sys/start")" = 38912 ] && [ "$(cat "$sys/size")" = 98304 ] || blocked size
[ "$(sed -n 's/^PARTNAME=//p' "$sys/uevent")" = boot_a ] || blocked label
[ -d "$sys/holders" ] || blocked holders
holders=$(ls -A "$sys/holders") || blocked holders
[ -z "$holders" ] || blocked busy
num=$(cat "$sys/dev")
[ "$num" = 179:4 ] || blocked device
for f in /proc/1/mountinfo /proc/self/mountinfo; do
    awk -v n="$num" '$3==n {used=1} END{if(!NR || used)exit 1}' "$f" || blocked mounted
done
# SHA-256 of the eight bytes d00dfeed00f132ab, matching the magic and declared size.
[ "$(printf ABC | dd bs=2 count=1 2>/dev/null)" = AB ] || blocked count
sig=$(dd if="$boot" bs=8 count=1 2>/dev/null | sha256sum | awk '{print $1}')
if [ "$sig" != 88a393a1504c069be43e2dd23e9935464d4d60b70dc5ac83a6c053ff2f92450d ]; then
    echo fit-header-unconfirmed
    exit 0
fi
# Two bounded reads share the same open file position. Both write only to the hash pipe.
{
    dd bs=512 count=30873 2>/dev/null && dd bs=171 count=1 2>/dev/null
} < "$boot" | sha256sum | awk '{print "fit-hash",$1}'
