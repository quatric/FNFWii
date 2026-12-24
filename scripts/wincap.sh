# Sourced by cemuTest.sh and ryujinxTest.sh (macOS). Captures the emulator's
# window at the script's "shot" times: under those emulators the BMPs the game
# reads back itself come out black or cut off.
#
#   wincap PID TITLE SCRIPT APP OUT
#
# APP is the game's folder on the emulated SD card. Needs permission to record
# the screen.

# the number of PID's window whose title matches TITLE, for screencapture
window() {
    osascript -l JavaScript -e 'ObjC.import("CoreGraphics");
function run(a) {
  var l = ObjC.deepUnwrap(ObjC.castRefToObject($.CGWindowListCopyWindowInfo($.kCGWindowListOptionAll, 0)));
  var w = l.filter(w => w.kCGWindowOwnerPID == a[0] && w.kCGWindowLayer == 0 && RegExp(a[1]).test(w.kCGWindowName || ""));
  return w.length ? w[0].kCGWindowNumber : "";
}' "$1" "$2"
}

wincap() {
    cap_limit=${TIMEOUT:-180}
    cap_start=$(date +%s)
    cap_alive() { kill -0 "$1" 2>/dev/null && [ $(($(date +%s) - cap_start)) -lt "$cap_limit" ]; }
    # Cemu holds back what the game writes until it exits, so the captures are
    # timed by the script, counted from when the game creates its log
    while cap_alive "$1" && [ ! -f "$4/shots/state.txt" ]; do sleep 0.2; done
    cap_prev=0
    awk '$1 == "shot" { print $2, $3 }' "$3" | sort -n >"$5/.shots"
    while read -r t name; do
        cap_alive "$1" || break
        sleep "$(awk "BEGIN { print $t - $cap_prev }")"
        cap_prev=$t
        id=$(window "$1" "$2")
        [ -n "$id" ] && screencapture -x -o -l "$id" "$5/$name.png" && echo "$5/$name.png"
    done <"$5/.shots"
    rm -f "$5/.shots"
    while cap_alive "$1" && [ ! -f "$4/autotest.done" ]; do sleep 1; done
}
