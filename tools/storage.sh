# Print only platform geometry, relevant mount fields and boot selection.
# Never return the raw kernel command line or filesystem identifiers.
for p in /sys/class/block/mmcblk0p[0-9]*; do
    [ -r "$p/uevent" ] || continue
    label=$(sed -n 's/^PARTNAME=//p' "$p/uevent")
    printf 'partition %s %s %s %s %s %s\n' "${p##*/}" "${label:-unknown}" "$(cat "$p/start")" "$(cat "$p/size")" "$(cat "$p/dev")" "$(cat "$p/ro")"
    for holder in "$p"/holders/*; do
        [ ! -e "$holder" ] || echo holder "${p##*/}" "${holder##*/}"
    done
done
for p in /sys/class/block/dm-[0-9]*; do
    [ -e "$p/dev" ] || continue
    echo mapped "${p##*/}" "$(cat "$p/dev")"
    for s in "$p"/slaves/*; do [ ! -e "$s" ] || echo slave "${p##*/}" "${s##*/}"; done
done
for ns in 1 self; do
    awk -v ns="$ns" '
    $5=="/" || $5=="/data/init_bin" || $5=="/mnt/onboard" || $5=="/mnt/aux" {
        for (i=7; i<NF; i++) if ($i=="-") {
            source=$(i+2)
            if (source !~ /^\/dev\/(root|mmcblk0p[0-9]+|dm-[0-9]+|disk\/by-partlabel\/[a-zA-Z0-9_-]+)$/) source="other"
            print "mount",ns,$3,$5,$6,$(i+1),source
            break
        }
    }' "/proc/$ns/mountinfo"
done
awk '{
    for(i=1;i<=NF;i++){
        split($i,a,"=")
        if(a[1]=="root"){
            if ($i ~ /^root=\/dev\/(mmcblk0p[0-9]+|dm-[0-9]+|root|disk\/by-partlabel\/[a-zA-Z0-9_-]+)$/) print "argument",$i
            else print "argument root=indirect"
        } else if ($i ~ /^(ro|rw|rootwait|rootfstype=[a-z0-9]+)$/) print "argument",$i
        else if (a[1] ~ /^(dm|dm-mod.create|verity|verify|rootflags|androidboot.veritymode|androidboot.verifiedbootstate|roothash|systemd.verity_root_data)$/) print "argument",a[1]"=present"
    }
}' /proc/cmdline
for n in boot_a boot_b system_a system_b waveform userdata recovery aux; do
    p=/dev/disk/by-partlabel/$n
    [ ! -b "$p" ] || echo link "$n" "$(readlink -f "$p")"
done
for p in /sys/kernel/config/usb_gadget/*/functions/mass_storage.*/lun.*/file; do
    [ -r "$p" ] || continue
    if [ -n "$(cat "$p")" ]; then echo lun assigned; else echo lun empty; fi
done
echo storage-done
