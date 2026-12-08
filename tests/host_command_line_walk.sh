#!/usr/bin/env bash
# The Host a race screen under the command line's --net-port and --net-key: it shows what the race will be, not the saved choice.
#   key   --net-port P --net-key K: INTERNET and port P shown; Left keeps INTERNET (no LAN race), the PORT's dialog does not open; HOST RACE
#         opens the internet race on P; the key never reaches the log
#   port  --net-port P only: LAN and port P shown, Right chooses INTERNET, still on P; out and in again: INTERNET on P; no port saved
# With HOST_COMMAND_LINE_SHOTS=DIR the screens are kept there as PPM pictures.
# usage: tests/host_command_line_walk.sh BUILD_DIR   (the folder holding tnfs; run from anywhere)
set -u
build=${1:?usage: host_command_line_walk.sh BUILD_DIR}
exe=$(cd "$build" && pwd)/tnfs
repo=$(cd "$(dirname "$0")/.." && pwd)
shots=${HOST_COMMAND_LINE_SHOTS:-}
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
base=$(python3 -I "$repo/tools/free_udp_ports.py" 16250 1 --lock-dir "$locks") || { echo "FAIL: no free port" >&2; exit 1; }
key=K7QM-2FXD-9RTA-HC4P
[ -n "$shots" ] && mkdir -p "$shots"

shot() { [ -n "$shots" ] && printf ',1500:SHOT:%s' "$1"; }
to_network="0:ESC,0:WAIT:mark:movie=:60,500:ESC,0:WAIT:mark:screen=game_mode:60,1500:DOWN,1000:ENTER,0:WAIT:mark:screen=name_box:60,500:ENTER,0:WAIT:mark:screen=network:60"
quit="3000:ESC,3000:ESC,0:WAIT:mark:yes_no:60,500:Y"   # Multiplayer to Game Mode, and out of the game
leave="4000:ESC,3000:Y,0:WAIT:mark:net_back=exit:60"   # the race's screen left: back on the Multiplayer screen

play() {   # play NAME SCRIPT ARGS...: the game's log in $work/NAME.log
    local name=$1 script=$2
    shift 2
    mkdir -p "$work/$name/user"
    (cd "$repo" && env SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_NET_LOOPBACK=1 TNFS_VERBOSE=1 TNFS_NO_SEND=1 TNFS_INPUT_SETTLE=1500 TNFS_INPUT_KEYS_APART=1 \
        TNFS_SHOT_DIR="$shots" TNFS_INPUT_SCRIPT="$script" timeout -k 5 200 "$exe" --user "$work/$name/user" --net-port "$base" "$@" >"$work/$name.log" 2>&1)
    local rc=$?
    grep -qaE "AddressSanitizer|runtime error:|SEGV" "$work/$name.log" && fail "$name: the game crashed"
    grep -q "bad TNFS_INPUT_SCRIPT item" "$work/$name.log" && fail "$name: a script item was dropped"
    [ "$rc" = 0 ] || { fail "$name: status $rc"; grep -aE 'mark:|input script|net' "$work/$name.log" | tail -14 >&2; }
}

s="$to_network,1000:ENTER,0:WAIT:mark:screen=host:60$(shot host_key),1000:LEFT,2000:DOWN,1000:ENTER,3000:DOWN$(shot host_key_after)"
s="$s,1000:ENTER,0:WAIT:mark:screen=central:60,$leave,$quit"
play key "$s" --net-key "$key"
log=$work/key.log
grep -q "mark:host_shown=internet port=$base\$" "$log" || fail "key: INTERNET on port $base was not shown: $(grep -a 'mark:host_shown' "$log" | head -1)"
grep -q "mark:host_type=lan" "$log" && fail "key: LAN was chosen under the command line's key"
grep -q "mark:dialog=host_port" "$log" && fail "key: the PORT's dialog opened under --net-port"
grep -q "mark:host_mode=internet port=$base\$" "$log" || fail "key: the internet race did not open on port $base: $(grep -a 'mark:host_mode' "$log" | head -1)"
grep -qaF -- "$key" "$log" && fail "key: the key reached the log"
grep -q "mark:net_back=exit" "$log" || fail "key: the hosted race was not left"

s="$to_network,1000:ENTER,0:WAIT:mark:screen=host:60$(shot host_port),1000:RIGHT,0:WAIT:mark:host_type=internet:30$(shot port_internet)"
s="$s,1000:ESC,0:WAIT:mark:screen=network:60,2000:ENTER,0:WAIT:mark:host_shown=internet:60,1000:ESC,0:WAIT:mark:screen=network:60,$quit"
play port "$s"
log=$work/port.log
grep -q "mark:host_shown=lan port=$base\$" "$log" || fail "port: LAN on port $base was not shown first: $(grep -a 'mark:host_shown' "$log" | head -1)"
grep -q "mark:host_type=internet" "$log" || fail "port: INTERNET was not chosen"
grep -q "mark:host_shown=internet port=$base\$" "$log" || fail "port: INTERNET on port $base was not shown again: $(grep -a 'mark:host_shown' "$log" | tail -1)"
ls "$work/port/user"/net_host_port*.txt >/dev/null 2>&1 && fail "port: a port was saved under --net-port"

[ "$failures" = 0 ] && echo "ok: the Host a race screen shows the command line's port and key"
exit $((failures != 0))
