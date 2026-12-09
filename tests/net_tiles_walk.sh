#!/usr/bin/env bash
# The Multiplayer screen walked in the game itself: Game Mode, Multiplayer, the name; the keys round the three tiles and CANCEL; Join a race (its screen: the type
# turned to INTERNET and back, HOST IP's dialog left, CONNECT with no IP refused, then SEARCH RACES: the games box opens (its "nothing found" state, and what it says to check, is only reached with NET_TILES_SHOTS: the 12 s pass is not waited for otherwise),
# Escape to the Join screen and to the tiles, Watch a race (the same screen), Escape, Escape, and the game is stopped. Nothing is hosted or joined (tools/link_loopback.sh does).
# With NET_TILES_SHOTS=DIR the screens are kept there as PPM pictures (NET_TILES_ARGS="--german" for the German ones).
# usage: tests/net_tiles_walk.sh BUILD_DIR   (the folder holding tnfs; run from anywhere)
set -u
build=${1:?usage: net_tiles_walk.sh BUILD_DIR}
exe=$(cd "$build" && pwd)/tnfs
repo=$(cd "$(dirname "$0")/.." && pwd)
shots=${NET_TILES_SHOTS:-}
work=$(mktemp -d)
locks=${TNFS_LINK_LOCKS:-${TMPDIR:-/tmp}/tnfs_link_ports}
base=""
cleanup() {
    [ -n "$base" ] && python3 -I -c 'import sys; sys.path.insert(0, sys.argv[1]); import free_udp_ports as F; F.release(sys.argv[2], int(sys.argv[3]))' "$repo/tools" "$locks" "$base"
    find "${work:?}" -delete 2>/dev/null
}
trap cleanup EXIT
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }

[ -f "$repo/original/SIMDATA/MISC/AL1.TRI" ] || { echo "skip: no original/"; exit 77; }
[ -x "$exe" ] || { echo "FAIL: no $exe" >&2; exit 1; }
base=$(python3 -I "$repo/tools/free_udp_ports.py" 16200 1 --lock-dir "$locks") || { echo "FAIL: no free port" >&2; exit 1; }
mkdir -p "$work/user"
[ -n "$shots" ] && mkdir -p "$shots"

shot_pass() { [ -n "$shots" ] && printf ',12000:SHIFT,1500:SHOT:none'; }
shot() { [ -n "$shots" ] && printf ',1500:SHOT:%s' "$1"; }

s="0:ELSE:LEFT:1,0:WAIT:mark:movie=:60,500:ESC,0:WAIT:mark:screen=title:60,0:ELSE:LEFT:1,0:WAIT:mark:screen=game_mode:60,1500:DOWN,1000:ENTER,0:WAIT:mark:screen=name_box:60,500:ENTER,0:WAIT:mark:screen=network:60"
s="$s$(shot host),1000:RIGHT$(shot join),1000:DOWN$(shot watch),1000:DOWN$(shot cancel),1000:UP,1000:UP"   # Up comes back to Join
s="$s,1000:ENTER,0:WAIT:mark:screen=join:60$(shot join_lan),1000:RIGHT$(shot join_internet),1000:LEFT"
s="$s,1000:DOWN,1000:ENTER,0:WAIT:mark:dialog=host_ip:60$(shot join_ip_dialog),1000:ESC"   # HOST IP's dialog, left as it was
s="$s,1500:DOWN,1000:DOWN,1000:DOWN,1000:ENTER,0:WAIT:mark:join_connect=refused:60$(shot join_no_ip)"   # CONNECT (the foot's left) with no IP: said on the right
s="$s,1000:UP,1000:ENTER,0:WAIT:mark:screen=net_box:60$(shot searching)$(shot_pass)"   # SEARCH RACES; with the pictures kept, a key that does nothing: the 12 s pass
s="$s,1000:ESC,3000:ESC,3000:DOWN,1000:ENTER,0:WAIT:mark:network=watch:60$(shot watching),1000:ESC"   # the game is stopped once its script is done: the way out to Game Mode is not walked

log=$work/log
. "$repo/tools/pids.sh"
(cd "$repo" && exec env SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_NET_LOOPBACK=1 TNFS_VERBOSE=1 TNFS_NO_SEND=1 TNFS_INPUT_SETTLE=1500 TNFS_INPUT_KEYS_APART=1 TNFS_SHOT_DIR="$shots" \
    TNFS_INPUT_SCRIPT="$s" timeout -k 5 170 "$exe" ${NET_TILES_ARGS:-} --user "$work/user" --net-port "$base" >"$log" 2>&1) &
pid=$!
n=0
while kill -0 "$pid" 2> /dev/null && ! grep -aq "input script: done" "$log" 2> /dev/null && [ "$n" -lt 1700 ]; do sleep 0.1; n=$((n + 1)); done
grep -aq "input script: done" "$log" 2> /dev/null && rc=0 || rc=1
pids_signal_children TERM "$pid"; kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
grep -qaE "AddressSanitizer|runtime error:|SEGV" "$log" && fail "the game crashed"
grep -q "bad TNFS_INPUT_SCRIPT item" "$log" && fail "a script item was dropped"
grep -q "mark:network=join" "$log" || fail "Join a race was not chosen"
grep -q "mark:network=watch" "$log" || fail "Watch a race was not chosen"
grep -q "mark:dialog=host_ip" "$log" || fail "HOST IP's dialog did not open"
grep -q "mark:join_connect=refused" "$log" || fail "CONNECT with no IP was not refused"
grep -q "mark:screen=net_box" "$log" || fail "SEARCH RACES did not open the games box"
grep -q "multiplayer: no " "$log" && fail "art missing: $(grep -a 'multiplayer: no ' "$log")"
[ "$rc" = 0 ] || { fail "the script did not run to its end"; grep -aE 'mark:|input script|net' "$log" | tail -12 >&2; }

[ "$failures" = 0 ] && echo "ok: the Multiplayer screen's tiles, the Join and Watch screens, the games box, and back out"
exit $((failures != 0))
