#!/bin/bash
# A replay plays with the conditions it was recorded with, not the settings': the CD's demos (no record) as the original plays, day and clear; a file with the record, its night and rain.
# The extras too (replay extras): a record with them plays the moon's gravity it had whatever the mode's file says now (the grip of now would
# take the car off its line); an older record without them keeps the switches of now, as before.
# Each case is its own ctest test (they run in parallel): `cd` the CD's replay under night and rain settings, `recorded` the same replay
# with a night and rain record under day and clear settings. The conditions are logged as the replay starts, so each run ends it with
# Esc once it races, and TNFS_REPLAY_EXIT=1 ends the process there instead of holding the last picture: a clean exit, not the timeout.
# The mode too (replay mode): a replay plays in the mode it was recorded in, over the player's, and leaves port.cfg as it was; an older file
# with rain, which only Restomod starts, plays in Restomod; the wet grip and reversed rows are the record's.
# usage: replay_conditions.sh TNFS REPO WORK cd|recorded|extras|extras_old|mode_old|mode_recorded|mode_grip|storm [DATA]
set -u
UNSEEDED=1195   # the first strike with seed 0
TNFS=$1 REPO=$2 WORK=$3 CASE=$4 DATA=${5:-$2/original}
RPL=$DATA/GAMEDATA/REPLAY/REPLAY1.RPL
[ -f "$RPL" ] || { echo "skip (no $RPL)"; exit 77; }
mkdir -p "$WORK"
WORK=$(mktemp -d "$WORK/run.XXXXXX")
trap 'rc=$?; if [ "$rc" -ne 0 ] && [ "${TNFS_KEEP_RUN:-0}" = 1 ]; then echo "kept: $WORK" >&2; else find "$WORK" -delete; fi' EXIT   # its run dir goes with it; kept only on a failure with TNFS_KEEP_RUN=1
mkdir -p "$WORK/mods" "$WORK/user"
fail() { echo "FAIL: $1"; exit 1; }

play() {   # the replay file, the port.cfg's time and weather (restomod.cfg's lunar_gravity $4, 0 without): the log's conditions line after Esc
    if [ -n "${PROFILE:-}" ]; then   # the mode cases: port.cfg as the game writes it now, so a start of its own does not rewrite it
        printf 'profile=%s\npsx_dir=\n' "$PROFILE" > "$WORK/user/port.cfg"
    else
        printf 'profile=restomod\nlight_effects=1\nlight_time=%s\nweather=%s\n' "$2" "$3" > "$WORK/user/port.cfg"
    fi
    cp "$WORK/user/port.cfg" "$WORK/port.cfg.was"
    printf 'lunar_gravity=%s\n' "${4:-0}" > "$WORK/user/restomod.cfg"
    env TNFS_REPLAY_EXIT=1 TNFS_INPUT_SETTLE=300 TNFS_INPUT_SCRIPT="0:WAIT:mark:${RACING:-spray_v4=1}:40,1000:ESC" \
        SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy \
        timeout -k 5 50 "$TNFS" --data "$DATA" --user "$WORK/user" --mods "$WORK/mods" --replay "$1" > "$WORK/run.out" 2>&1
    rc=$?
    [ "$rc" -eq 0 ] || fail "the replay did not end by itself after Esc (status $rc): $(tail -3 "$WORK/run.out")"
    grep -a "${PICK:-replay conditions}" "$WORK/user/logs/spirited-drive.log" | tail -1
}

with_record() {   # the CD's replay with its trailers and the conditions record's 8 bytes $2 (python bytes) to $1
    python3 - "$RPL" "$1" "$2" <<'P'
import sys
d = open(sys.argv[1], "rb").read()
d += b"TNFSPNT1" + bytes([0xff] * 8)
d += b"TNFSSNW1" + bytes(8)
d += b"TNFSCND1" + bytes(eval(sys.argv[3]))
open(sys.argv[2], "wb").write(d)
P
}

said() { grep -aqF "$1" "$WORK/user/logs/spirited-drive.log" || fail "the log has no '$1': $(grep -a -e '^mode:' -e ' mode:' "$WORK/user/logs/spirited-drive.log")"; }
kept_port_cfg() { cmp -s "$WORK/port.cfg.was" "$WORK/user/port.cfg" || fail "the replay changed port.cfg: $(cat "$WORK/user/port.cfg")"; }

case $CASE in
mode_old)   # an older port's file with rain (no mode), the player in Stock: it plays in Restomod with Restomod's wet grip, and Stock is back after
    with_record "$WORK/rain.rpl" "[0, 2, 0, 0, 0, 0, 0, 0]"
    PROFILE=stock PICK="replay mode" play "$WORK/rain.rpl" day clear >/dev/null || fail "the run"
    said "mode: restomod forced by a replay"
    said "replay mode: restomod, rain grip 1, "
    said "mode: back to stock"
    kept_port_cfg
    ;;
mode_recorded)   # a record of Stock with reversed rows (byte 15: mode 1, rows 8), the player in Restomod: it plays Stock with them
    with_record "$WORK/stock.rpl" "[0, 0, 0, 0, 0, 0, 0, 9]"
    PROFILE=restomod RACING=spray_v4=0 PICK="replay mode" play "$WORK/stock.rpl" day clear >/dev/null || fail "the run"
    said "mode: stock forced by a replay"
    said "replay mode: stock, rain grip 0, reverse rows 1"
    said "mode: back to restomod"
    kept_port_cfg
    ;;
mode_grip)   # a Restomod record of rain driven without the wet grip (byte 15: 3), played from Restomod: no switch, and no wet grip
    with_record "$WORK/dry.rpl" "[0, 2, 0, 0, 0, 0, 0, 3]"
    PROFILE=restomod PICK="replay mode" play "$WORK/dry.rpl" day clear >/dev/null || fail "the run"
    said "replay mode: restomod, rain grip 0, reverse rows 0"
    grep -aq "forced by a replay" "$WORK/user/logs/spirited-drive.log" && fail "the player's own mode was forced"
    kept_port_cfg
    ;;
cd)   # the CD's replay, the settings at night and rain: it plays day and clear, as the original
    got=$(play "$RPL" night rain) || { echo "$got"; exit 1; }
    [ "$got" = "replay conditions (the original's): time 0, weather 0, reverse 0" ] || fail "a CD replay under night and rain settings: '$got'"
    ;;
recorded)   # the same replay with the record of a race at night (3) in rain (2), the settings day and clear: it plays night and rain
    python3 - "$RPL" "$WORK/night.rpl" <<'P'
import sys
d = open(sys.argv[1], "rb").read()
d += b"TNFSPNT1" + bytes([0xff] * 8)
d += b"TNFSSNW1" + bytes(8)
d += b"TNFSCND1" + bytes([3, 2, 0]) + bytes(5)
open(sys.argv[2], "wb").write(d)
P
    got=$(play "$WORK/night.rpl" day clear) || { echo "$got"; exit 1; }
    [ "$got" = "replay conditions (recorded): time 3, weather 2, reverse 0" ] || fail "a recorded night and rain replay under day and clear settings: '$got'"
    ;;
extras)   # a record of a race with the moon's gravity (marker 1, moon 1, gravity 1, gravel 0), the mode's file's gravity off: it plays the moon's
    # (dep59 Lunar L2: played alone there is no Lunar pick and no switch, so the moon here is the record's own)
    with_record "$WORK/moon.rpl" "[0, 0, 0, 1, 1, 1, 0, 0]"
    got=$(PICK="replay extras" play "$WORK/moon.rpl" day clear 0) || { echo "$got"; exit 1; }
    [ "$got" = "replay extras (recorded): moon 1, gravity 1, gravel 0" ] || fail "a recorded moon replay with the gravity off now: '$got'"
    ;;
extras_old)   # an older port's record (no extras), the mode's file's gravity on every track (2): it plays the switches of now, as before
    with_record "$WORK/old.rpl" "[0, 0, 0, 0, 0, 0, 0, 0]"
    got=$(PICK="replay extras" play "$WORK/old.rpl" day clear 2) || { echo "$got"; exit 1; }
    case $got in "replay extras (now): moon 0, gravity 1, gravel "*) ;; *) fail "an older record with the gravity on now: '$got'" ;; esac
    ;;
storm)   # a record of a storm: its lightning is placed by the replay's own seed, not where a race without one has it, the same each time it plays
    with_record "$WORK/storm.rpl" "[0, 3, 0, 0, 0, 0, 0, 0]"
    got=$(PICK="storm: first strike" play "$WORK/storm.rpl" day clear) || { echo "$got"; exit 1; }
    case $got in "storm: first strike at tick "[0-9]*) ;; *) fail "no storm line: '$got'" ;; esac
    [ "$got" != "storm: first strike at tick $UNSEEDED" ] || fail "the strikes are not placed by the race's seed: '$got'"
    again=$(PICK="storm: first strike" play "$WORK/storm.rpl" day clear) || { echo "$again"; exit 1; }
    [ "$again" = "$got" ] || fail "the replay's strikes moved between two plays: '$got', '$again'"
    ;;
*) fail "no case $CASE (cd, recorded, extras, extras_old, mode_old, mode_recorded, mode_grip or storm)" ;;
esac
echo PASS
