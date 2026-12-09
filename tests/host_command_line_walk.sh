#!/usr/bin/env bash
# The Host a race screen under the command line's --net-port and --net-key: it shows what the race will be, not the saved choice.
#   key   --net-port P --net-key K: INTERNET and port P shown; Left keeps INTERNET (no LAN race); HOST RACE
#         opens the internet race on P; the key never reaches the log
#   port  --net-port P only: LAN and port P shown, Right chooses INTERNET, still on P; out and in again: INTERNET on P; no port saved
# The two run side by side, each on its own port and in its own folder.
# With HOST_COMMAND_LINE_SHOTS=DIR the screens are kept there as PPM pictures.
# usage: tests/host_command_line_walk.sh BUILD_DIR   (the folder holding tnfs; run from anywhere)
set -u
. "$(dirname "$0")/../tools/pids.sh"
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
base=$(python3 -I "$repo/tools/free_udp_ports.py" 16250 2 --lock-dir "$locks") || { echo "FAIL: no free port" >&2; exit 1; }
key=K7QM-2FXD-9RTA-HC4P
[ -n "$shots" ] && mkdir -p "$shots"

shot() { [ -n "$shots" ] && printf ',500:SHOT:%s' "$1"; }
# Keys on Game Mode, the Host a race screen and the yes/no box stay 1000 ms or more apart: those screens take a key only once they have seen
# no key down, and a key sent 300 ms after the last is lost on a loaded runner (as in host_internet_walk.sh).
# the title is cut short by a Left sent only when Game Mode has not come within 1 s (ELSE), as tools/link_loopback.sh's start
to_network="0:ESC,0:WAIT:mark:movie=:60,500:ESC,0:WAIT:mark:screen=title:60,0:ELSE:LEFT:1,0:WAIT:mark:screen=game_mode:60,1500:DOWN,1000:ENTER,0:WAIT:mark:screen=name_box:60,500:ENTER,0:WAIT:mark:screen=network:60"
leave="1000:ESC,0:ELSE:ESC:3,0:WAIT:mark:yes_no:60,1000:Y,0:WAIT:mark:net_back=exit:60"   # the race's screen left: back on the Multiplayer screen

play() {   # play NAME PORT SCRIPT ARGS...: the game's log in $work/NAME.log, its status in $work/NAME.rc
    local name=$1 port=$2 script=$3
    shift 3
    mkdir -p "$work/$name/user"
    (cd "$repo" && exec env SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_NET_LOOPBACK=1 TNFS_VERBOSE=1 TNFS_NO_SEND=1 TNFS_INPUT_SETTLE=500 TNFS_INPUT_KEYS_APART=1 \
        TNFS_SHOT_DIR="$shots" TNFS_INPUT_SCRIPT="$script" timeout -k 5 200 "$exe" --user "$work/$name/user" --net-port "$port" "$@" >"$work/$name.log" 2>&1) &
    local pid=$! n=0
    # the game is stopped once its script is done: the way out through the yes/no box would only wait on screens the checks do not read
    while kill -0 "$pid" 2>/dev/null && ! grep -aqs "input script: done" "$work/$name.log" && [ "$n" -lt 2100 ]; do sleep 0.1; n=$((n + 1)); done
    if kill -0 "$pid" 2>/dev/null; then
        grep -aqs "input script: done" "$work/$name.log" || echo "FAIL: $name: the script did not finish" >&2
        pids_signal_children TERM "$pid"; kill "$pid" 2>/dev/null
        wait "$pid" 2>/dev/null
        echo 0 >"$work/$name.rc"
    else
        wait "$pid"; echo $? >"$work/$name.rc"
    fi
}
played() {   # played NAME: what the run of NAME left: a crash, a dropped item, a status
    local name=$1 rc
    rc=$(cat "$work/$name.rc")
    grep -qaE "AddressSanitizer|runtime error:|SEGV" "$work/$name.log" && fail "$name: the game crashed"
    grep -q "bad TNFS_INPUT_SCRIPT item" "$work/$name.log" && fail "$name: a script item was dropped"
    [ "$rc" = 0 ] || { fail "$name: status $rc"; grep -aE 'mark:|input script|net' "$work/$name.log" | tail -14 >&2; }
}

key_port=$base port_port=$((base + 1))
s="$to_network,1000:ENTER,0:WAIT:mark:screen=host:60$(shot host_key),1500:LEFT,1000:DOWN,1000:DOWN$(shot host_key_after)"   # the Left logs nothing under the key (nothing changes): it waits out the fade (mark:screen=host comes before it), so it is not lost
key_script="$s,1000:ENTER,0:WAIT:mark:screen=central:60,$leave"

s="$to_network,1000:ENTER,0:WAIT:mark:screen=host:60$(shot host_port),1000:RIGHT,0:ELSE:RIGHT:3,0:WAIT:mark:host_type=internet:30$(shot port_internet)"   # a Right the screen took before its fade ended (mark:screen=host comes before it) is sent again after 3 s
port_script="$s,1000:ESC,0:ELSE:ESC:3,0:WAIT:mark:screen=network:60,1000:ENTER,0:WAIT:mark:host_shown=internet:60,1000:ESC,0:ELSE:ESC:3,0:WAIT:mark:screen=network:60"   # an Esc the screen took before its fade ended is sent again after 3 s
play key "$key_port" "$key_script" --net-key "$key" &
play port "$port_port" "$port_script" &
wait

played key
log=$work/key.log
grep -q "mark:host_shown=internet port=$key_port\$" "$log" || fail "key: INTERNET on port $key_port was not shown: $(grep -a 'mark:host_shown' "$log" | head -1)"
grep -q "mark:host_type=lan" "$log" && fail "key: LAN was chosen under the command line's key"
grep -q "mark:host_mode=internet port=$key_port\$" "$log" || fail "key: the internet race did not open on port $key_port: $(grep -a 'mark:host_mode' "$log" | head -1)"
grep -qaF -- "$key" "$log" && fail "key: the key reached the log"
grep -q "mark:net_back=exit" "$log" || fail "key: the hosted race was not left"

played port
log=$work/port.log
grep -q "mark:host_shown=lan port=$port_port\$" "$log" || fail "port: LAN on port $port_port was not shown first: $(grep -a 'mark:host_shown' "$log" | head -1)"
grep -q "mark:host_type=internet" "$log" || fail "port: INTERNET was not chosen"
grep -q "mark:host_shown=internet port=$port_port\$" "$log" || fail "port: INTERNET on port $port_port was not shown again: $(grep -a 'mark:host_shown' "$log" | tail -1)"
ls "$work/port/user"/net_host_port*.txt >/dev/null 2>&1 && fail "port: a port was saved under --net-port"

[ "$failures" = 0 ] && echo "ok: the Host a race screen shows the command line's port and key"
exit $((failures != 0))
