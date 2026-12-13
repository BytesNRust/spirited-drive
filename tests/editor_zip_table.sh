#!/bin/sh
# Deliver > Zip of a kit car, headless: the table of what the zip will hold (each file the player's own, the CD's as it is, or a CD file changed) comes up before any zip
# is written, Write zip then writes it, and a CD file the CD does not have blocks it. Needs the player's game files (original/): skipped without them.
# The zip to share is build/<id>-<version>.zip, a format 2 one: none of the CD's files in it, and the game installs it from the same CD.
# usage: editor_zip_table.sh EDITOR REPO GAME
. "$(dirname "$0")/editor_headless_common.sh"
repo=$2
game=$3
[ -f "$repo/original/SIMDATA/CARFAMS/TSUPRA.CFM" ] || { echo "skip: no original/"; exit 77; }
ws="$work/ws"
mkdir -p "$ws"
run() { "$editor" --workspace "$ws" --user "$work/u" --cd "${CD:-$repo/original}" --port-data "$repo/data" "$@"; }

out=$(run --frames 10 --steps new-car:0 2>&1) || fail "New car: $out"
kit="$ws/cars/car-supra"
rm -f "$kit/build/"*.zip

out=$(run --frames 10 "$kit" --steps zip-ask,print-zip 2>&1) || fail "Zip asked: $out"
for f in SIMDATA/CARFAMS/CARSUPRA.CFM SIMDATA/CARFAMS/CARSUPRA.PDN SIMDATA/CARSPECS/CARSUPRA.PBS; do
    echo "$out" | grep -qE "^zip file: $f (cd|patched) " || fail "$f is not named as the CD's: $(echo "$out" | grep '^zip')"
done
echo "$out" | grep -q '^zip file: card.png own ' || fail "card.png is not the player's own: $(echo "$out" | grep '^zip')"
echo "$out" | grep -q '^zip file: mod.ini own ' || fail "mod.ini is not the player's own: $(echo "$out" | grep '^zip')"
ls "$kit/build/"*.zip >/dev/null 2>&1 && fail "a zip was written before the table was accepted"
[ -s "$kit/studio/cd_hashes.ini" ] || fail "the CD's hashes were not kept"

# the car the kit started from is written down by New car: "Sound from", which the author edits, does not change the table
table=$(echo "$out" | grep '^zip file: SIMDATA')
grep -qx 'base=TSUPRA' "$kit/studio/origin.ini" 2>/dev/null || fail "New car did not record the car the kit started from"
same_table() {   # $1: what was changed
    out=$(run --frames 10 "$kit" --steps zip-ask,print-zip 2>&1) || fail "Zip with $1: $out"
    now=$(echo "$out" | grep '^zip file: SIMDATA')
    [ "$now" = "$table" ] || fail "the table changed with $1: $now"
}
cp "$kit/mod.ini" "$work/mod.ini.was"
sed 's/^sound_from=.*/sound_from=viper/' "$work/mod.ini.was" >"$kit/mod.ini"
grep -qx 'sound_from=viper' "$kit/mod.ini" || fail "the card has no sound_from to change"
same_table "Sound from set to the Viper"
sed '/^sound_from=/d' "$work/mod.ini.was" >"$kit/mod.ini"
same_table "Sound from empty"
# a kit made before the record was kept: Sound from is what says it
cp "$work/mod.ini.was" "$kit/mod.ini"
mv "$kit/studio/origin.ini" "$work/origin.ini"
same_table "no record of the starting car"
mv "$work/origin.ini" "$kit/studio/origin.ini"

out=$(run --frames 10 "$kit" --steps zip-ask,zip-write 2>&1) || fail "Write zip: $out"
shared=$(ls "$kit/build/"car-supra-*.zip 2>/dev/null)
[ -n "$shared" ] || fail "no zip to share after Write zip: $out"
[ -f "$kit/build/car-supra.zip" ] || fail "Write zip did not leave the package Install takes: $out"
list=$(unzip -Z1 "$shared")
echo "$list" | grep -qx 'files.ini' || fail "the zip to share has no files.ini: $list"
echo "$list" | grep -qE '\.(CFM|PDN|PBS)$' && fail "the zip to share holds a car file made from the CD's: $list"
unzip -p "$shared" mod.ini | grep -qx 'format=2' || fail "the zip to share is not format 2"
# the catalogue's intake takes it with no CD, and says how many of its files come from one
intake=$("$game" --user "$work/intake" --data "$work/none" --check-mod --no-cd "$shared" 2>"$work/intake.log") || fail "the intake refuses the zip to share: $(cat "$work/intake.log")"
echo "$intake" | grep -qE '^ok-no-cd car-supra [^ ]+ car 2 [1-9][0-9]*$' || fail "the intake says of the zip to share: $intake"
mkdir -p "$work/player"
"$game" --user "$work/player" --data "$repo/original" --install "$shared" >"$work/install.log" 2>&1 || fail "the game did not install the zip to share: $(cat "$work/install.log")"
cmp -s "$work/player/mods/car-supra/SIMDATA/CARFAMS/CARSUPRA.CFM" "$kit/build/piece/SIMDATA/CARFAMS/CARSUPRA.CFM" || fail "the installed car file is not the built one"

# the player's own path: Deliver > Zip brings the table up, its Write zip button writes the zip
rm -f "$kit/build/"*.zip
out=$(run --window 1280x800 --frames 10 "$kit" --steps ui-click:deliver,ui-click:build,zip-wait,ui-click:zip_write,zip-wait 2>&1) || fail "Deliver > Zip in the window: $out"
ls "$kit/build/"*.zip >/dev/null 2>&1 || fail "no zip after Deliver > Zip and Write zip: $out"
# then a button shows the package in its folder
out=$(run --window 1280x800 --frames 10 "$kit" --steps ui-click:deliver,ui-click:build,zip-wait,ui-click:zip_write,zip-wait,patience:10,ui-click:show_zip 2>&1) || fail "no Show folder after a car's Zip: $out"
echo "$out" | grep -q '^reveal: .*/build/car-supra-[0-9.]*\.zip$' || fail "Show folder does not point at the car's zip to share: $(echo "$out" | grep '^reveal')"
# the Library's record of it (Packed), there after the build that follows Write zip has run its check
grep -q '^packed=car-supra-.*\.zip$' "$kit/studio/check.ini" || fail "Write zip is not recorded for the Library: $(cat "$kit/studio/check.ini" 2>&1)"
grep -q '^problems=' "$kit/studio/check.ini" || fail "the check of the build after Write zip is not recorded: $(cat "$kit/studio/check.ini" 2>&1)"

# each kind of "From" has its own "(?)", which says what the zip does with such a file
out=$(run --window 1280x800 --frames 10 "$kit" --steps zip-ask,print-zip,ui-tip:zip_from_own,ui-tip:zip_from_cd,ui-tip:zip_from_patched 2>&1) || fail "the \"(?)\" of the table: $out"
echo "$out" | grep -q '^ui tip: zip_from_own: Your own file' || fail "no help on a file of your own: $(echo "$out" | grep '^ui tip')"
echo "$out" | grep -q '^ui tip: zip_from_cd: The CD.s file, unchanged' || fail "no help on a CD file as it is: $(echo "$out" | grep '^ui tip')"
echo "$out" | grep -q '^ui tip: zip_from_patched: Made from the CD.s file' || fail "no help on a changed CD file: $(echo "$out" | grep '^ui tip')"

# the version and the release notes, asked in the dialog: the card's version at first, the next one once that version has a zip to share
rm -f "$kit/build/"*.zip
was=$(sed -n 's/^version=//p' "$kit/mod.ini")
[ -n "$was" ] || fail "the kit's card has no version"
out=$(run --frames 10 "$kit" --steps zip-ask,print-zip,zip-write 2>&1) || fail "first zip: $out"
echo "$out" | grep -qx "zip version: $was" || fail "the first zip is not offered the card's version $was: $(echo "$out" | grep '^zip')"
out=$(run --window 1280x800 --frames 10 "$kit" --steps zip-ask,print-zip,ui-at:zip_notes,0.5,ui-text:Louder\ exhaust,ui-click:zip_write,zip-wait 2>&1) || fail "second zip: $out"
next=$(echo "$out" | sed -n 's/^zip version: //p')
[ -n "$next" ] && [ "$next" != "$was" ] || fail "the second zip is not offered a next version after $was: $(echo "$out" | grep '^zip')"
[ -f "$kit/build/car-supra-$next.zip" ] || fail "no car-supra-$next.zip: $(ls "$kit/build") $out"
[ -f "$kit/build/car-supra-$was.zip" ] || fail "the zip of $was is gone"
grep -qx "version=$next" "$kit/mod.ini" || fail "the card did not take version $next"
unzip -p "$kit/build/car-supra-$next.zip" mod.ini >"$work/shared.ini"
grep -qx "version=$next" "$work/shared.ini" || fail "the zip to share does not say version $next: $(cat "$work/shared.ini")"
grep -qx 'notes=Louder exhaust' "$work/shared.ini" || fail "the zip to share does not have the notes: $(cat "$work/shared.ini")"
unzip -p "$kit/build/car-supra.zip" mod.ini | grep -qx "version=$next" || fail "the package Install takes is not version $next"
# a version of the author's own, typed over the offered one
out=$(run --window 1280x800 --frames 10 "$kit" --steps zip-ask,ui-at:zip_version,0.5,key:BackSpace,key:BackSpace,key:BackSpace,key:BackSpace,key:BackSpace,key:BackSpace,key:BackSpace,key:BackSpace,ui-text:7.0,ui-click:zip_write,zip-wait 2>&1) || fail "typed version: $out"
[ -f "$kit/build/car-supra-7.0.zip" ] || fail "no car-supra-7.0.zip: $(ls "$kit/build") $out"
grep -qx 'version=7.0' "$kit/mod.ini" || fail "the card did not take the typed version"

# a CD without one of the files the car starts from: the table says so, no zip
mkdir -p "$work/part" && cp -R "$repo/original/." "$work/part/" && rm "$work/part/SIMDATA/CARSPECS/TSUPRA.PBS"
rm -f "$kit/build/"*.zip
out=$(CD="$work/part" run --frames 10 "$kit" --steps zip-ask,print-zip,zip-write 2>&1) || fail "Zip with a CD that lacks a file: $out"
echo "$out" | grep -q '^zip file: SIMDATA/CARSPECS/CARSUPRA.PBS missing ' || fail "the missing CD file is not named: $(echo "$out" | grep '^zip')"
echo "$out" | grep -q '^zip-write: .*not on the CD' || fail "Write zip was not refused: $out"
out=$(CD="$work/part" run --window 1280x800 --frames 10 "$kit" --steps zip-ask,ui-tip:zip_from_missing 2>&1) || fail "the \"(?)\" of a missing file: $out"
echo "$out" | grep -q '^ui tip: zip_from_missing: It starts from this file' || fail "no help on a missing CD file: $(echo "$out" | grep '^ui tip')"
ls "$kit/build/"*.zip >/dev/null 2>&1 && fail "a zip was written with a CD file missing"

[ "$failures" = 0 ] || exit 1
echo "ok: the zip's table, Write zip and a CD that lacks a file"
