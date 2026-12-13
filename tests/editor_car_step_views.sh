#!/bin/sh
# The car's Card, Handling and Sound steps each show their own rows of the card, headless: a row of another step is not there to click; with no step
# chosen the panel shows everything. A bad value in a row the step does not show is still told.
# usage: editor_car_step_views.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"
kit=$work/kit
mkdir -p "$work/ws" "$kit/model/near/bank"
printf 'id=own\nname=Own\nversion=1\ntype=car\nstem=MYCAR\n' >"$kit/mod.ini"
studio() { TNFS_NO_SEND=1 perl -e 'alarm 60; exec @ARGV' "$editor" "$kit" --workspace "$work/ws" --user "$work/u" --window 1440x900 --frames 10 --steps "$1" >"$work/log" 2>&1; }
shows() { studio "${1:+ui-click:$1,}ui-click:$2" || fail "step ${1:-none}: $2 is not there: $(tail -2 "$work/log")"; }
hides() { studio "${1:+ui-click:$1,}ui-click:$2" && fail "step ${1:-none}: $2 is there"; }

for w in card_Version sound_from_box physics_box add_color; do shows "" "$w"; done
shows step_Card card_Version
shows step_Card add_color
hides step_Card sound_from_box
hides step_Card physics_box
shows step_Handling physics_box
hides step_Handling card_Version
hides step_Handling sound_from_box
hides step_Handling add_color
shows step_Sound sound_from_box
hides step_Sound card_Version
hides step_Sound physics_box
hides step_Sound add_color

hides step_Sound hidden_problem
# a year longer than the game shows, typed on the Card step, told on the Sound step too
studio "ui-click:step_Card,ui-click:card_Year,ui-text:12345678901234567890,patience:5,ui-click:step_Sound,ui-click:hidden_problem" ||
    fail "the Sound step does not tell the Card's problem: $(tail -2 "$work/log")"

[ "$failures" = 0 ] && echo ok
exit "$failures"
