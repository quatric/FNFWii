#!/bin/sh
# Runs the 3DS build in Azahar with a scripted autotest.txt and saves the
# screenshots it asks for as PNGs.
#
#   scripts/azaharTest.sh OUTDIR SCRIPT.txt
#
# Needs: `make -f Makefile.3ds`, data_out-3ds/ (tools/convert.py --platform 3ds),
# Azahar and Pillow. AZAHAR overrides Azahar's path, NEW3DS=false emulates an
# old 3DS. Azahar runs with its home folder moved under OUTDIR (macOS), so your
# own Azahar settings and SD card are left alone.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
out=$1
script=$2
azahar=${AZAHAR:-/Applications/Azahar.app/Contents/MacOS/azahar}
[ -f "$here/FNFWii.3dsx" ] && [ -d "$here/data_out-3ds" ] || { echo "build and convert first" >&2; exit 1; }
mkdir -p "$out"
work=$(cd "$out" && pwd)/.azahar
home="$work/home"
user="$home/Library/Application Support/Azahar"
app="$user/sdmc/3ds/FNFWii"
# the emulator profile is kept between runs; only the game's folder starts clean
rm -rf "$app" "$work/azahar.log"
mkdir -p "$app" "$user/config"
ln -s "$here/data_out-3ds" "$app/data"
cp "$script" "$app/autotest.txt"
cmp -s "$here/FNFWii.3dsx" "$work/FNFWii.3dsx" || cp "$here/FNFWii.3dsx" "$work/"
[ -f "$user/config/qt-config.ini" ] || cat > "$user/config/qt-config.ini" <<EOF
[Audio]
volume=0
volume\\default=false
[Miscellaneous]
check_for_update_on_start=false
check_for_update_on_start\\default=false
[System]
is_new_3ds=${NEW3DS:-true}
is_new_3ds\\default=false
[UI]
confirmClose=false
confirmClose\\default=false
pauseWhenInBackground=false
pauseWhenInBackground\\default=false
EOF
# Azahar holds the boot behind a warning when a shell is its parent, so start it as an
# orphan (parented to launchd; keep the `;`, `a && b &` would leave a shell waiting);
# the ROM path is unique to this run, which
# identifies our process.
stop() {
    kill $pid 2>/dev/null || true
    sleep 1
    kill -9 $pid 2>/dev/null || true
}
# The game writes log.txt right after it starts during an autotest; Azahar now and
# then fails to boot it, so launch again if it does not appear.
pid=
for attempt in 1 2 3 4 5 6; do
    (cd "$work"; HOME="$home" CFFIXED_USER_HOME="$home" __CFBundleIdentifier=org.azahar-emu.azahar \
        nohup "$azahar" "$work/FNFWii.3dsx" >"$work/azahar.log" 2>&1 &)
    for _ in $(seq 1 40); do
        sleep 1
        pid=$(ps -axo pid=,args= | grep -F "MacOS/azahar $work/FNFWii.3dsx" | grep -v grep | awk '{print $1}')
        [ -f "$app/log.txt" ] && break
    done
    [ -f "$app/log.txt" ] && break
    echo "Azahar did not start the game (attempt $attempt)" >&2
    [ -n "$pid" ] && stop
done
[ -f "$app/log.txt" ] || exit 1
i=0
limit=${TIMEOUT:-180}
while [ $i -lt "$limit" ]; do
    sleep 1
    i=$((i + 1))
    kill -0 $pid 2>/dev/null || break
    [ -f "$app/autotest.done" ] && break
done
sleep 2
stop
cp "$app/log.txt" "$app/shots/state.txt" "$out/" 2>/dev/null || true
for f in "$app"/shots/*.bmp; do
    [ -f "$f" ] || continue
    n=$(basename "$f" .bmp)
    python3 -I -c "from PIL import Image; import sys; Image.open(sys.argv[1]).save(sys.argv[2])" "$f" "$out/$n.png"
    echo "$out/$n.png"
done
[ -f "$app/autotest.done" ] && echo "finished" || echo "did not finish (timeout or crash)"
