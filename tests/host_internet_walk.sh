#!/usr/bin/env bash
# The Host a race screen walked in the game itself: Multiplayer, Host a race, Escape from it (back on the tiles), Host a race again,
# INTERNET, its PORT's dialog showing the port saved for internet races (the walk's port, put in the player's folder first), HOST RACE: the
# encrypted host opens on --net-port's port, the invitation box comes up (its key never reaches the log), its Enter leaves for the race's
# screen, whose INVITE... shows it again; out of it, Host a race once more: INTERNET still chosen, LAN, HOST RACE, out, and out of the game.
# With HOST_INTERNET_SHOTS=DIR the screens are kept there as PPM pictures (HOST_INTERNET_ARGS="--german" for the German ones).
# usage: tests/host_internet_walk.sh BUILD_DIR   (the folder holding tnfs; run from anywhere)
set -u
build=${1:?usage: host_internet_walk.sh BUILD_DIR}
exe=$(cd "$build" && pwd)/tnfs
repo=$(cd "$(dirname "$0")/.." && pwd)
shots=${HOST_INTERNET_SHOTS:-}
work=$(mktemp -d)
locks=${TNFS_LINK_LOCKS:-${TMPDIR:-/tmp}/tnfs_link_ports}
base=""
cleanup() {
    [ -n "$base" ] && python3 -I -c 'import sys; sys.path.insert(0, sys.argv[1]); import free_udp_ports as F; F.release(sys.argv[2], int(sys.argv[3]))' "$repo/tools" "$locks" "$base"
    find "${work:?}" -delete 2>/dev/null
}
trap cleanup EXIT
failures=0
# a failure also says which check it was, in a GATE-LOG line (tools/ci_gate_notes.sh prints it in the Gate's public log): our own words up to the first colon, never the output after it
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); gate_msg="$*"; echo "GATE-LOG: host_internet_walk: ${gate_msg%%:*}"; }

[ -f "$repo/original/SIMDATA/MISC/AL1.TRI" ] || { echo "skip: no original/"; exit 77; }
[ -x "$exe" ] || { echo "FAIL: no $exe" >&2; exit 1; }
base=$(python3 -I "$repo/tools/free_udp_ports.py" 16240 1 --lock-dir "$locks") || { echo "FAIL: no free port" >&2; exit 1; }
mkdir -p "$work/user"
printf '%s\n' "$base" >"$work/user/net_host_port.txt"   # the internet race's saved port
[ -n "$shots" ] && mkdir -p "$shots"

shot() { [ -n "$shots" ] && printf ',1500:SHOT:%s' "$1"; }
yes=Y
case " ${HOST_INTERNET_ARGS:-} " in *" --german "*) yes=J ;; esac
# A key on a screen that has just come keeps its time (the screen's mark is logged before it reads keys); a key on a screen already reading
# them comes 1000 ms after the last, and a click once the screen is still (TNFS_INPUT_SETTLE). Game Mode and the yes/no
# box take a key only once they have seen no key down, and a key pressed while they still draw the last one's change is held through that
# read and lost (300 ms lost a DOWN on a loaded runner under ASan; then ENTER turned INTERNET back to LAN). The title's 5 s hold is cut by a LEFT when Game
# Mode has not come 1 s on (a LEFT does nothing there). The race's screen takes its Escape a while after its mark: a second Escape goes 3 s on
# if the yes/no box has not come, and the box's answer goes on the box's own mark (the box drains a key sent before it)
leave="1000:ESC,0:WAIT:mark:yes_no:60,1000:$yes,0:WAIT:mark:net_back=exit:60"   # the race's screen left: back on the Multiplayer screen

s="0:ESC,0:WAIT:mark:movie=:60,500:ESC,0:WAIT:mark:screen=title:20,0:ELSE:LEFT:1,0:WAIT:mark:screen=game_mode:60,1500:DOWN,1000:ENTER,0:WAIT:mark:screen=name_box:60,500:ENTER,0:WAIT:mark:screen=network:60"
# The Multiplayer screen and the Host a race screen log mark:keys_up once they have read no key down (as they open, after a dialog or a journey,
# and after each key): there the next key goes on it, its WAIT right after the key before, so its watch is armed as that key begins
nu=",0:WAIT:mark:keys_up screen=network:60" hu=",0:WAIT:mark:keys_up screen=host:60"
s="$s$nu,0:ENTER$hu$(shot host_lan),0:ESC$nu"
s="$s,0:ENTER$hu,0:RIGHT$hu$(shot host_internet)"
s="$s,0:DOWN$hu,0:ENTER,0:WAIT:mark:dialog=host_port:30$(shot host_port),1000:ESC$hu"
s="$s,0:DOWN$hu,0:ENTER,0:WAIT:mark:invitation:60$(shot invitation),1000:ENTER"
s="$s,0:WAIT:mark:screen=central:60$(shot hosting),300:CLICK:560:42,0:WAIT:mark:invitation copied=:60$(shot invite_again),1000:ENTER"
s="$s$(shot hosting_after),$leave$nu"   # INVITE... in the last box: the invitation again
s="$s,0:ENTER$hu,0:LEFT$hu,0:DOWN$hu,0:DOWN$hu,0:ENTER,0:WAIT:mark:screen=central:60$(shot lan_hosting),300:CLICK:560:42,0:WAIT:mark:invitation copied=:60$(shot lan_invite),1000:ENTER,$leave$nu"   # a LAN race: its address copied after HOST RACE, INVITE... shows it
s="$s,0:ESC,0:WAIT:mark:screen=game_mode:60,1500:ESC,0:WAIT:mark:yes_no:60,1000:$yes"   # to Game Mode, and out

log=$work/log
(cd "$repo" && env SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_NET_LOOPBACK=1 TNFS_VERBOSE=1 TNFS_NO_SEND=1 TNFS_INPUT_SETTLE=1500 TNFS_INPUT_KEYS_APART=1 TNFS_SHOT_DIR="$shots" \
    TNFS_INPUT_SCRIPT="$s" timeout -k 5 200 "$exe" ${HOST_INTERNET_ARGS:-} --user "$work/user" --net-port "$base" >"$log" 2>&1)
rc=$?
grep -qaE "AddressSanitizer|runtime error:|SEGV" "$log" && { fail "the game crashed"; echo "GATE-LOG: host_internet_walk: $(grep -aoE 'ERROR: [A-Za-z]+: [a-z-]+|runtime error|SEGV' "$log" | head -1)"; }
grep -q "bad TNFS_INPUT_SCRIPT item" "$log" && fail "a script item was dropped"
[ "$(grep -c "mark:screen=host" "$log")" -ge 3 ] || fail "Escape did not leave the Host a race screen, or it did not open again"
grep -q "mark:host_type=internet" "$log" || fail "INTERNET was not chosen"
grep -q "mark:host_port=$base\$" "$log" || fail "the internet race's saved port was not shown: $(grep -a 'mark:host_port' "$log" | head -1)"
grep -q "mark:host_mode=internet port=$base\$" "$log" || fail "the internet race did not open on port $base: $(grep -a 'mark:host_mode' "$log" | head -1)"
grep -q "mark:invitation copied=" "$log" || fail "no invitation box"
grep -q "mark:lan_address copied=" "$log" || fail "the LAN race did not copy its address"
[ "$(grep -c "mark:invitation copied=" "$log")" -ge 3 ] || fail "INVITE... did not show the LAN race's invitation"
[ "$(grep -c "mark:invitation copied=" "$log")" -ge 2 ] || fail "INVITE... did not show the invitation again"
grep -q "mark:internet_key=dropped" "$log" || fail "the internet race's key outlived its game"
grep -q "mark:host_type=lan" "$log" || fail "LAN was not chosen again"
grep -q "mark:host_mode=lan port=$base\$" "$log" || fail "the LAN race did not open on port $base"
[ -e "$work/user/net_host_port_lan.txt" ] && fail "the LAN race's default port was written"
grep -q "encrypted game could not start" "$log" && fail "the encrypted host did not start"
grep -qaE '[0-9A-HJKMNP-TV-Z]{4}-[0-9A-HJKMNP-TV-Z]{4}-[0-9A-HJKMNP-TV-Z]{4}-[0-9A-HJKMNP-TV-Z]{4}' "$log" && fail "a key reached the log: $(grep -naoE '[0-9A-HJKMNP-TV-Z]{4}-[0-9A-HJKMNP-TV-Z]{4}-[0-9A-HJKMNP-TV-Z]{4}-[0-9A-HJKMNP-TV-Z]{4}' "$log" | head -2 | tr '\n' ' ')"
[ "$(grep -c 'mark:net_back=exit' "$log")" -ge 2 ] || fail "a hosted race was not left"
[ "$rc" = 0 ] || { fail "status $rc"; echo "GATE-LOG: host_internet_walk: $(grep -aoE 'input script: step [0-9]+: WAIT [a-z_]+:[a-z_ =]{0,40} timed out after [0-9]+ s' "$log" | head -1)"; grep -aE 'mark:|input script|net' "$log" | tail -14 >&2; }

[ "$failures" = 0 ] && echo "ok: the Host a race screen, the invitation, and back out"
exit $((failures != 0))
