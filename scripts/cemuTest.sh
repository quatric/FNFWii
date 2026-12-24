#!/bin/sh
# Runs the Wii U build in Cemu with a scripted autotest.txt. At each screenshot
# it asks for, the Cemu window is captured as a PNG (macOS): the BMPs the game
# reads back itself come out black under Cemu.
#
#   scripts/cemuTest.sh OUTDIR SCRIPT.txt
#
# Needs: `make -f Makefile.wiiu`, data_out/ (tools/convert.py) and Cemu, and
# permission to record the screen.
# CEMU is the path of Cemu's executable, CEMU_SETTINGS an optional settings.xml
# to start the test profile from. Cemu runs with its home folder moved under
# OUTDIR (macOS), so your own Cemu settings and SD card are left alone.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
out=$1
script=$2
cemu=${CEMU:-/Applications/Cemu.app/Contents/MacOS/Cemu}
[ -f "$here/FNFWii.rpx" ] && [ -d "$here/data_out" ] || { echo "build and convert first" >&2; exit 1; }
mkdir -p "$out"
work=$(cd "$out" && pwd)/.cemu
home="$work/home"
user="$home/Library/Application Support/Cemu"
app="$user/sdcard/wiiu/apps/FNFWii"
# the emulator profile is kept between runs; only the game's folder starts clean
rm -rf "$app" "$work/cemu.log"
mkdir -p "$app"
ln -s "$(cd "$here/data_out" && pwd -P)" "$app/data"
cp "$script" "$app/autotest.txt"
cp "$here/FNFWii.rpx" "$work/"
if [ -n "${CEMU_SETTINGS:-}" ] && [ ! -f "$user/settings.xml" ]; then
    cp "$CEMU_SETTINGS" "$user/settings.xml"
fi
(cd "$work"; HOME="$home" CFFIXED_USER_HOME="$home" \
    nohup "$cemu" -g "$work/FNFWii.rpx" >"$work/cemu.log" 2>&1 &)
sleep 3
pid=$(ps -axo pid=,args= | grep -F -- "-g $work/FNFWii.rpx" | grep -v grep | awk '{print $1}')
[ -n "$pid" ] || { echo "Cemu did not start" >&2; exit 1; }
. "$here/scripts/wincap.sh"
wincap $pid FPS "$script" "$app" "$out"
sleep 2
kill $pid 2>/dev/null || true
sleep 1
kill -9 $pid 2>/dev/null || true
cp "$app/log.txt" "$app/shots/state.txt" "$out/" 2>/dev/null || true
[ -f "$app/autotest.done" ] && echo "finished" || echo "did not finish (timeout or crash)"
