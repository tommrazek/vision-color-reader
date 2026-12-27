#!/bin/sh
# Run from a checkout. Never source code from the mounted reader.
set -eu
umask 077
here=$(CDPATH= cd -P "$(dirname "$0")" && pwd)
exec python3 -I -B "$here/tools/installer.py" "$@"
