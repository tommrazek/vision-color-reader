set -eu
export PATH=/bin:/usr/bin PRODUCT=monzaKobo PLATFORM=mt8113t-ntx
export HOME=/root LC_ALL=C TMPDIR=/tmp KOREADER_DIR=/opt/koreader
export STARDICT_DATA_DIR=/mnt/onboard/dictionaries EXT_FONT_DIR=/mnt/onboard/fonts
export KO_HOME=/mnt/onboard/.vision-color/$1 VC_PROFILE=$1
export LD_LIBRARY_PATH=/opt/koreader/libs:/usr/lib:/lib
mkdir -p "$KO_HOME"
test -f "$KO_HOME/settings.reader.lua" || cp "/etc/$1.lua" "$KO_HOME/settings.reader.lua"
test -f "$KO_HOME/defaults.custom.lua" || printf '%s\n' 'return {KOBO_LIGHT_ON_START=-1, KOBO_SYNC_BRIGHTNESS_WITH_NICKEL=false}' > "$KO_HOME/defaults.custom.lua"
if test "$1" = zen; then
    mkdir -p "$KO_HOME/settings/ZenOS"
    test -f "$KO_HOME/settings/ZenOS/config.lua" || cp /etc/config.lua "$KO_HOME/settings/ZenOS/config.lua"
fi
cd /opt/koreader
./fbdepth -d 32 -R UR
exec ./luajit reader.lua
