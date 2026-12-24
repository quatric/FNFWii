#!/bin/sh
# Runs the desktop (SDL2) build with a scripted autotest.txt and saves the
# screenshots it asks for as PNGs. Tests the SDL renderer and software mixer
# that the Wii U and Switch ports use.
#
#   scripts/hosttest.sh OUTDIR SCRIPT.txt
#
# Needs: `make -f Makefile.host`, data_out/ (tools/convert.py) and Pillow.
# FNF_HEADLESS=1 (default) keeps the window hidden and the audio silent.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
out=$1
script=$2
bin="$here/build-host/fnfwii"
[ -x "$bin" ] && [ -d "$here/data_out" ] || { echo "run make -f Makefile.host and convert the data first" >&2; exit 1; }
mkdir -p "$out"
work="$out/.host"
rm -rf "$work"; mkdir -p "$work"
ln -s "$here/data_out" "$work/data"
cp "$bin" "$work/fnfwii"
cp "$script" "$work/autotest.txt"
if [ "${FNF_HEADLESS:-1}" = 1 ]; then
    export FNF_HEADLESS=1; export SDL_AUDIODRIVER=${SDL_AUDIODRIVER:-dummy}
fi
(cd "$work" && exec ./fnfwii) >"$work/host.log" 2>&1 &
pid=$!
i=0
limit=${TIMEOUT:-180}
while [ $i -lt "$limit" ]; do
    sleep 1
    i=$((i + 1))
    kill -0 $pid 2>/dev/null || break
    [ -f "$work/autotest.done" ] && break
done
sleep 2
kill $pid 2>/dev/null || true
wait $pid 2>/dev/null || true
cp "$work/log.txt" "$work/shots/state.txt" "$out/" 2>/dev/null || true
for f in "$work"/shots/*.bmp; do
    [ -f "$f" ] || continue
    n=$(basename "$f" .bmp)
    python3 -I -c "from PIL import Image; import sys; Image.open(sys.argv[1]).save(sys.argv[2])" "$f" "$out/$n.png"
    echo "$out/$n.png"
done
[ -f "$work/autotest.done" ] && echo "finished" || { echo "did not finish (timeout or crash)"; tail -5 "$work/host.log"; }
