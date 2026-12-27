id -u
cat /etc/rootfs-version
cat /etc/rootfs-pipeline-id
cut -c1-40 /usr/local/Kobo/revinfo
uname -r
uname -v
/usr/bin/hwdetect.sh
/usr/bin/hwdetect.sh --platform
ntx_hwconfig -S 1 -p /dev/disk/by-partlabel/hwcfg PCB
tr -d '\000' < /proc/device-tree/model
printf '\n'
