#!/bin/sh
# The head-to-head's traffic and police settings reach the race: Restomod's file sets them, the field has that many, the race draws a frame;
# the file untouched or Stock: the exe's field.
# usage: race_field_settings.sh TNFS ORIGINAL_DIR
set -u
tnfs=$1
orig=$2
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
export SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIODRIVER=dummy TNFS_NO_SEND=1

[ -f "$orig/SIMDATA/MISC/CY1.TRI" ] || { echo "skip: no CY1.TRI"; exit 77; }

field() {   # NAME PROFILE KEYS EXPECTED
    mkdir -p "$work/$1"
    echo "profile=$2" > "$work/$1/port.cfg"
    [ -z "$3" ] || printf '%b' "$3" > "$work/$1/$2.cfg"
    timeout -k 5 200 "$tnfs" --data "$orig" --user "$work/$1" --drive CY1 --racers 2 --type 1 --node 500 --screenshot "$work/$1.ppm" >"$work/out" 2>"$work/err" ||
        fail "$1 did not race: $(tail -3 "$work/err")"
    got=$(grep "race field:" "$work/$1/logs/spirited-drive.log" | tail -1)
    case $got in *"$4"*) ;; *) fail "$1: want '$4', got: ${got:-no race field line}" ;; esac
    # what the race's records will note: police (1 off, 2 pursuit), traffic (1 less, 2 none)
    got=$(grep "race record notes:" "$work/$1/logs/spirited-drive.log" | tail -1)
    case $got in *"$5"*) ;; *) fail "$1: want '$5', got: ${got:-no record notes line}" ;; esac
}

field untouched restomod "" "2 racers, police 1, traffic 6" "police 0, traffic 0"
field less restomod 'traffic_amount=1\n' "2 racers, police 1, traffic 3" "police 0, traffic 1"
field police_alone restomod 'traffic_amount=2\n' "2 racers, police 1, traffic 0" "police 0, traffic 2"
field alone restomod 'traffic_amount=2\nno_police=1\n' "2 racers, police 0, traffic 0" "police 1, traffic 2"
field stock stock 'traffic_amount=2\nno_police=1\n' "2 racers, police 1, traffic 6" "police 0, traffic 0"
# Pursuit waits for a later release: a saved key reads as the original's police
field pursuit restomod 'pursuit=1\n' "2 racers, police 1, traffic 6" "police 0, traffic 0"
grep -q "pursuit: [0-9]* patrols" "$work/pursuit/logs/spirited-drive.log" && fail "pursuit: patrols were placed"
field pursuit_alone restomod 'pursuit=1\ntraffic_amount=2\n' "2 racers, police 1, traffic 0" "police 0, traffic 2"
field pursuit_no_police restomod 'pursuit=1\nno_police=1\n' "2 racers, police 0, traffic 6" "police 1, traffic 0"
field pursuit_stock stock 'pursuit=1\n' "2 racers, police 1, traffic 6" "police 0, traffic 0"

[ "$failures" -eq 0 ] && echo "race_field_settings: ok"
exit $((failures != 0))
