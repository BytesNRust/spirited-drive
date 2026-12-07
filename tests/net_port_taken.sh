#!/usr/bin/env bash
# Multiplayer when its UDP port is already taken: the network service does not start ("net_udp_open: port N: Address already in use",
# "BUG: init network service FAILED"), Game Mode says "Network not available." and stays. (The CD's games box read a NULL there once and
# crashed: SIGSEGV, status 139.) The port taken is a free one found by tools/free_udp_ports.py
# and claimed, as the link tests' own are, so other ctests of the machine do not meet it.
# The game's own run, not tools/link_loopback.sh: that waits for a hosted game, which never comes (a step's 60 s sat out). Here the script waits for the refusal and then leaves
# the game by Game Mode's Escape ("Exit to system ?", Yes): a game that stayed there and lives ends with status 0.
# usage: tests/net_port_taken.sh BUILD_DIR   (the folder holding tnfs; run from anywhere)
set -u
build=${1:?usage: net_port_taken.sh BUILD_DIR}
exe=$(cd "$build" && pwd)/tnfs
repo=$(cd "$(dirname "$0")/.." && pwd)
work=$(mktemp -d)
locks=${TNFS_LINK_LOCKS:-${TMPDIR:-/tmp}/tnfs_link_ports}
holder="" base=""
cleanup() {
    [ -n "$holder" ] && kill "$holder" 2>/dev/null
    [ -n "$base" ] && python3 -I -c 'import sys; sys.path.insert(0, sys.argv[1]); import free_udp_ports as F; F.release(sys.argv[2], int(sys.argv[3]))' "$repo/tools" "$locks" "$base"
    find "${work:?}" -delete 2>/dev/null
}
trap cleanup EXIT
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }

[ -f "$repo/original/SIMDATA/MISC/AL1.TRI" ] || { echo "skip: no original/"; exit 77; }
[ -x "$exe" ] || { echo "FAIL: no $exe" >&2; exit 1; }
base=$(python3 -I "$repo/tools/free_udp_ports.py" 16100 1 --lock-dir "$locks") || { echo "FAIL: no free port" >&2; exit 1; }
python3 -I -c 'import socket, sys, time
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.bind(("127.0.0.1", int(sys.argv[1]))); print("held", flush=True); time.sleep(600)' "$base" >"$work/holder" &
holder=$!
disown "$holder" 2>/dev/null   # its kill at the end is no news
for _ in $(seq 1 50); do grep -q held "$work/holder" 2>/dev/null && break; sleep 0.1; done
grep -q held "$work/holder" || { echo "FAIL: the port $base was not taken" >&2; exit 1; }

# the way in: the boot picture and the title close themselves (no Esc a fixed time after the start or after the title: a late one finds the next screen already marked, and
# its WAIT times out), the movie is skipped once its mark is there; Game Mode: Multiplayer, which says there is no network; Escape, Yes
script="0:ELSE:LEFT:1,0:WAIT:mark:movie=:60,500:ESC,0:WAIT:mark:screen=title:60,0:ELSE:LEFT:1,0:WAIT:mark:screen=game_mode:60"
script="$script,1500:DOWN,1000:ENTER,0:WAIT:mark:game_mode=no_network:60"
script="$script,5000:ESC,0:WAIT:mark:yes_no:60,500:Y"   # the banner passes, Escape asks; the box drains keys sent before it reads them
mkdir -p "$work/user"
log=$work/log
(cd "$repo" && env SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_NET_LOOPBACK=1 TNFS_VERBOSE=1 TNFS_INPUT_SETTLE=1500 TNFS_INPUT_SCRIPT="$script" \
    timeout -k 5 150 "$exe" --user "$work/user" --net-port "$base" >"$log" 2>&1)
rc=$?
# what the failures say is the run's own words only (the names of the marks the game reached, no game log): this runs in CI with the CD's data, in a public log
reached=$(grep -ao 'mark:[a-z_]*' "$log" | sort -u | tr '\n' ' ')
netlines=$(grep -aE 'net_udp_open|init network' "$log" | head -3 | sed 's/^[^a-z]*//' | tr '\n' '|' | cut -c1-200)   # the game's own words about the socket: a port number and an error text
inuse=0; grep -q "Address already in use" "$log" && inuse=1
grep -q "Address already in use" "$log" || fail "the game did not meet the taken port (status $rc; marks reached: $reached)"
grep -q "mark:banner=Network not available." "$log" || fail "Game Mode did not say there is no network (status $rc; port refused: $inuse; marks reached: $reached)"
grep -q "mark:screen=name_box" "$log" && fail "the name box opened with no network"
grep -qaE "AddressSanitizer|runtime error:|SEGV" "$log" && fail "the game crashed on the taken port"
[ "$rc" = 0 ] || fail "the game did not exit by itself (status $rc; 139, 134, 138: died of a signal; 3: a step timed out; marks reached: $reached)"
[ "$failures" = 0 ] || echo "GATE-LOG: net_port_taken: status $rc, the port refused $inuse, marks reached: $reached, net lines: $netlines"   # tools/ci_gate_notes.sh prints it in the Gate's public log
[ "$failures" = 0 ] && echo "ok: the game on taken port $base said so on Game Mode and exited"
exit $((failures != 0))
