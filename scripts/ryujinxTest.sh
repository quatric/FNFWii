#!/bin/sh
# Runs the Switch build in Ryujinx with a scripted autotest.txt. At each
# screenshot it asks for, the Ryujinx window is captured as a PNG (macOS).
#
#   scripts/ryujinxTest.sh OUTDIR SCRIPT.txt
#
# Needs: `make -f Makefile.switch`, data_out/ (tools/convert.py), Ryujinx 1.4.0
# and permission to record the screen. Ryubing 1.4.18 does not get through this
# game without firmware installed. RYUJINX is the path of its executable,
# RYUJINX_CONFIG an optional Config.json to start the test profile from. All of
# its data is kept under OUTDIR, so your own settings and SD card are left alone.
# No keys or firmware are needed: an empty prod.keys stops the "Keys not found"
# dialog from blocking the launch.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
out=$1
script=$2
ryu=${RYUJINX:-/Applications/Ryujinx.app/Contents/MacOS/Ryujinx}
[ -f "$here/FNFWii.nro" ] && [ -d "$here/data_out" ] || { echo "build and convert first" >&2; exit 1; }
mkdir -p "$out"
work=$(cd "$out" && pwd)/.ryujinx
root="$work/root"
app="$root/sdcard/switch/FNFWii"
# the emulator profile is kept between runs; only the game's folder starts clean
rm -rf "$app" "$work/ryujinx.log"
mkdir -p "$app" "$root/system"
[ -f "$root/system/prod.keys" ] || : >"$root/system/prod.keys"
ln -s "$(cd "$here/data_out" && pwd -P)" "$app/data"
cp "$script" "$app/autotest.txt"
cp "$here/FNFWii.nro" "$work/"
if [ -n "${RYUJINX_CONFIG:-}" ] && [ ! -f "$root/Config.json" ]; then
    cp "$RYUJINX_CONFIG" "$root/Config.json"
fi
(cd "$work"; nohup "$ryu" --root-data-dir "$root" "$work/FNFWii.nro" >"$work/ryujinx.log" 2>&1 &)
sleep 3
pid=$(ps -axo pid=,args= | grep -F -- "--root-data-dir $root " | grep -v grep | awk '{print $1}')
[ -n "$pid" ] || { echo "Ryujinx did not start" >&2; exit 1; }
. "$here/scripts/wincap.sh"
wincap $pid '^Ryujinx' "$script" "$app" "$out"
sleep 2
kill $pid 2>/dev/null || true
sleep 2
kill -9 $pid 2>/dev/null || true
cp "$app/log.txt" "$app/shots/state.txt" "$out/" 2>/dev/null || true
[ -f "$app/autotest.done" ] && echo "finished" || echo "did not finish (timeout or crash)"
