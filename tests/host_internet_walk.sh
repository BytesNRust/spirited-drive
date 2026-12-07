#!/usr/bin/env bash
# Host a race's LAN / Internet choice walked in the game itself: Multiplayer, Host a race, Escape from the choice (back on the tiles),
# Host a race again, Internet, --net-port's port typed under it (saved for the next race once the race opened on it): the encrypted host opens on --net-port's port, the invitation box comes up (its key never reaches the log),
# its Enter leaves for the race's screen, whose INVITE... shows it again; out of it, Host a race once more with LAN (the first word, Enter alone), out, and out of the game.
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
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }

[ -f "$repo/original/SIMDATA/MISC/AL1.TRI" ] || { echo "skip: no original/"; exit 77; }
[ -x "$exe" ] || { echo "FAIL: no $exe" >&2; exit 1; }
base=$(python3 -I "$repo/tools/free_udp_ports.py" 16240 1 --lock-dir "$locks") || { echo "FAIL: no free port" >&2; exit 1; }
mkdir -p "$work/user"
[ -n "$shots" ] && mkdir -p "$shots"

shot() { [ -n "$shots" ] && printf ',1500:SHOT:%s' "$1"; }
yes=Y
case " ${HOST_INTERNET_ARGS:-} " in *" --german "*) yes=J ;; esac
leave="4000:ESC,3000:$yes,0:WAIT:mark:net_back=exit:60"   # the race's screen left: back on the Multiplayer screen

s="0:WAIT:mark:movie=:60,500:ESC,0:WAIT:mark:screen=game_mode:60,1500:DOWN,1000:ENTER,0:WAIT:mark:screen=name_box:60,500:ENTER,0:WAIT:mark:screen=network:60"
s="$s,1000:ENTER,0:WAIT:mark:yes_no:60$(shot where),1000:ESC,0:WAIT:mark:host_where=back:60"
s="$s,2000:ENTER,0:WAIT:mark:yes_no:60,1000:RIGHT$(shot where_internet),1000:TEXT:$base$(shot where_port),1000:ENTER,0:WAIT:mark:invitation:60$(shot invitation),1000:ENTER"
s="$s,0:WAIT:mark:screen=central:60$(shot hosting),2000:CLICK:560:42,0:WAIT:mark:invitation copied=:60$(shot invite_again),1000:ENTER"
s="$s$(shot hosting_after),$leave"   # INVITE... in the last box: the invitation again
s="$s,3000:ENTER,0:WAIT:mark:yes_no:60,1000:ENTER,0:WAIT:mark:screen=central:60,$leave"
s="$s,3000:ESC,3000:ESC,0:WAIT:mark:yes_no:60,500:$yes"   # to Game Mode, and out

log=$work/log
(cd "$repo" && env SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_NET_LOOPBACK=1 TNFS_VERBOSE=1 TNFS_NO_SEND=1 TNFS_INPUT_SETTLE=1500 TNFS_INPUT_KEYS_APART=1 TNFS_SHOT_DIR="$shots" \
    TNFS_INPUT_SCRIPT="$s" timeout -k 5 200 "$exe" ${HOST_INTERNET_ARGS:-} --user "$work/user" --net-port "$base" >"$log" 2>&1)
rc=$?
grep -qaE "AddressSanitizer|runtime error:|SEGV" "$log" && fail "the game crashed"
grep -q "bad TNFS_INPUT_SCRIPT item" "$log" && fail "a script item was dropped"
grep -q "mark:host_where=back" "$log" || fail "Escape did not leave the choice"
grep -q "mark:host_where=internet" "$log" || fail "Internet was not chosen"
grep -q "mark:host_mode=internet port=$base\$" "$log" || fail "the internet race did not open on port $base: $(grep -a 'mark:host_mode' "$log" | head -1)"
grep -q "mark:invitation copied=" "$log" || fail "no invitation box"
[ "$(grep -c "mark:invitation copied=" "$log")" -ge 2 ] || fail "INVITE... did not show the invitation again"
grep -q "mark:internet_key=dropped" "$log" || fail "the internet race's key outlived its game"
grep -q "mark:host_port=$base\$" "$log" || fail "the typed port was not taken: $(grep -a 'mark:host_port' "$log" | head -1)"
[ "$(cat "$work/user/net_host_port.txt" 2>/dev/null)" = "$base" ] || fail "the typed port was not saved"
grep -q "mark:host_where=lan" "$log" || fail "LAN was not the first word"
grep -q "mark:host_mode=lan port=$base\$" "$log" || fail "the LAN race did not open on port $base"
grep -q "encrypted game could not start" "$log" && fail "the encrypted host did not start"
grep -qaE '[0-9A-HJKMNP-TV-Z]{4}-[0-9A-HJKMNP-TV-Z]{4}-[0-9A-HJKMNP-TV-Z]{4}-[0-9A-HJKMNP-TV-Z]{4}' "$log" && fail "a key reached the log: $(grep -naoE '[0-9A-HJKMNP-TV-Z]{4}-[0-9A-HJKMNP-TV-Z]{4}-[0-9A-HJKMNP-TV-Z]{4}-[0-9A-HJKMNP-TV-Z]{4}' "$log" | head -2 | tr '\n' ' ')"
[ "$(grep -c 'mark:net_back=exit' "$log")" -ge 2 ] || fail "a hosted race was not left"
[ "$rc" = 0 ] || { fail "status $rc"; grep -aE 'mark:|input script|net' "$log" | tail -14 >&2; }

[ "$failures" = 0 ] && echo "ok: Host a race's LAN / Internet choice, the invitation, and back out"
exit $((failures != 0))
