#!/bin/sh
# The car's Card, Handling and Sound steps each show their own rows of the card, headless: a row of another step is not there to click; with no step
# chosen the panel shows everything. A bad value in a row the step does not show is still told.
# usage: editor_car_step_views.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"
kit=$work/kit
mkdir -p "$work/ws" "$kit/model/near/bank"
printf 'id=own\nname=Own\nversion=1\ntype=car\nstem=MYCAR\n' >"$kit/mod.ini"
studio() { TNFS_NO_SEND=1 perl -e 'alarm 60; exec @ARGV' "$editor" "$kit" --workspace "$work/ws" --user "$work/u" --window 1440x900 --frames 10 --steps "$1" >"$work/log" 2>&1; }
# one launch a step: the rows it shows (ui-rect) and the rows it does not (ui-absent)
views() {   # STEP "SHOWN..." "HIDDEN..."
    steps=${1:+ui-click:$1,}patience:10
    for w in $2; do steps="$steps,ui-rect:$w"; done
    for w in $3; do steps="$steps,ui-absent:$w"; done
    studio "$steps" || fail "step ${1:-none}: $(tail -2 "$work/log")"
}

views "" "card_Version sound_from_box physics_box add_color" ""
views step_Card "card_Version add_color" "sound_from_box physics_box"
views step_Handling "physics_box" "card_Version sound_from_box add_color"
views step_Sound "sound_from_box" "card_Version physics_box add_color hidden_problem"
# and ui-absent does tell a widget that is there
studio "ui-click:step_Card,patience:10,ui-absent:card_Version" && fail "ui-absent passed a row that is there"
grep -q "ui-absent:card_Version: the widget is drawn" "$work/log" || fail "ui-absent failed for another reason: $(tail -2 "$work/log")"

# a year longer than the game shows, typed on the Card step, told on the Sound step too
studio "ui-click:step_Card,ui-click:card_Year,ui-text:12345678901234567890,patience:5,ui-click:step_Sound,ui-click:hidden_problem" ||
    fail "the Sound step does not tell the Card's problem: $(tail -2 "$work/log")"

[ "$failures" = 0 ] && echo ok
exit "$failures"
