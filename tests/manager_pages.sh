#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Spirited Drive Manager, headless: it opens on Play, which says what to do, each row of the menu opens its page, and Settings shows the player folder (--user, as in the game;
# its button opens it) and the game's program: --game, else the tnfs beside the Manager.
# It is drawn in the game's reds, not Dear ImGui's blue.
# The shipped Manager has Play and Settings; Editions, Mods and Catalogue are hidden (their code is tested in the build that keeps them).
# usage: manager_pages.sh <tnfs-launcher> <repo> <tnfs-launcher-content>
set -eu
manager=$1
content=$3
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_manager.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
has() { grep -qxF "$1" "$work/out" || fail "no line '$1'"; }

mkdir "$work/player" "$work/beside"
: > "$work/a game"
"$content" --user "$work/player" --game "$work/a game" --frames 3 \
    --click page_editions --click page_installed --click page_settings --click page_play > "$work/out" 2>&1 || fail "the Manager did not run"
pages=$(sed -n 's/^page: //p' "$work/out" | tr '\n' ' ')
[ "$pages" = "Play Editions Mods Settings Play " ] || fail "the pages were: $pages"
has "player folder: $work/player"
has "game: $work/a game"
# the style follows the display's scale: 1 here (no display asks for more)
has "display scale: 1.00"
# the brand's two faces are in: a font that did not load would say MISSING (and the Manager would not open)
has "font: body Atkinson Hyperlegible 15, titles Copperplate CC 24"
has "art: background 1920x1280"

# the window the player sees: the game's red on it, no blue
"$manager" --user "$work/player" --frames 3 --shot "$work/play.png" > "$work/out" 2>&1 || fail "the Manager did not take a picture"
python3 -I - "$2/tools" "$work/play.png" >> "$work/out" 2>&1 <<'EOF' || fail "the window is not drawn in the game's reds"
import sys
sys.path.insert(0, sys.argv[1])
from rgb_image import Image
pic = Image.open(sys.argv[2])
w, h = pic.size
pixels = [pic.getpixel((x, y)) for y in range(h) for x in range(w)]
# the art is really drawn (a software renderer draws nothing of a triangle too large): the cream rule under the header
rule = pic.getpixel((w // 2, 85))
if not (rule[0] > 200 and rule[1] > 180 and rule[2] > 140):
    sys.exit(f"the header's cream rule is not there: {rule}")
side = pic.getpixel((w - 8, h // 2))   # the margin at the panel's right, under no shade: the art, not black
if not (side[0] > 40 and side[0] > 2 * side[1]):
    sys.exit(f"the art is not beside the panel: {side}")
red = sum(1 for r, g, b in pixels if r > 80 and r > 2 * g and r > 2 * b)
blue = sum(1 for r, g, b in pixels if b > 80 and b > r + 40)
print("red pixels %d, blue pixels %d" % (red, blue))
sys.exit(0 if red > 500 and blue == 0 else 1)
EOF

# the first page tells a new player what to do
"$content" --user "$work/player" --frames 3 --click play_hint > "$work/out" 2>&1 || fail "the Play page does not say what to do"
grep -q '^play hint: To add cars or tracks, install them on Mods, then' "$work/out" || fail "the Play page names the Installed tab, not Mods: $(grep '^play hint' "$work/out")"

# the Mods page says where mods are used
"$content" --user "$work/player" --frames 3 --click page_installed > "$work/out" 2>&1 || fail "the Manager did not run"
has "mods note: Mods are used in Restomod's editions; Stock and Restored load none."
"$content" --user "$work/player" --frames 3 --click page_settings > "$work/out" 2>&1 || fail "the Manager did not run"
! grep -q '^mods note:' "$work/out" || fail "the Mods note is on another page"

# the first page has a plain line to the project's Discussions; a scripted run says the address instead of opening the browser, and sends nothing
"$manager" --user "$work/player" --frames 3 --click feedback_link > "$work/out" 2>&1 || fail "the Play page has no feedback link"
has "open page: https://github.com/BytesNRust/spirited-drive/discussions"

# the Play page opens with the game's icon, its name and version; each mode has one line saying what it is
"$manager" --user "$work/player" --frames 3 --click mode_stock --click mode_restored --click mode_restomod > "$work/out" 2>&1 || fail "the Manager did not run"
grep -q '^play header: Spirited Drive .*|icon=yes$' "$work/out" || fail "the Play page has no header with the icon"
has "mode note: The 1996 game as it shipped."
has "mode note: The same game on a modern screen."
grep -q '^mode note: Weather, four times of day' "$work/out" || fail "Restomod has no line saying what it is"
"$manager" --user "$work/player" --frames 3 --click page_settings > "$work/out" 2>&1 || fail "the Manager did not run"
grep -q '^play header:' "$work/out" && [ "$(grep -c '^play header:' "$work/out")" = 1 ] || fail "the header belongs to the Play page"

# Play is the big button at the right of the top bar, under the header, with a margin to the window's edge (960 wide)
"$manager" --user "$work/player" --game "$work/a game" --frames 3 > "$work/out" 2>&1 || fail "the Manager did not run"
line=$(sed -n 's/^play button: //p' "$work/out" | head -1)
[ -n "$line" ] || fail "the Play button was not drawn"
python3 -I - "$line" <<'EOF2' || fail "the Play button is not big and at the right with a margin: $line"
import sys
x, y, w, h = (float(v) for v in sys.argv[1].split("|"))
sys.exit(0 if x + w <= 960 - 12 and x + w >= 960 - 60 and w >= 100 and h >= 36 and 90 < y < 150 else 1)
EOF2

# Settings says the state of the game: found with the version, missing, or not found
"$manager" --user "$work/player" --game "$work/a game" --frames 3 --click page_settings > "$work/out" 2>&1 || fail "the Manager did not run"
grep -q '^settings: Game found\. Version [0-9]' "$work/out" || fail "Settings does not say the game was found: $(grep '^settings' "$work/out")"
"$manager" --user "$work/player" --game "$work/no such game" --frames 3 --click page_settings > "$work/out" 2>&1 || fail "the Manager did not run"
grep -q '^settings: That file is missing' "$work/out" || fail "Settings does not say the file is missing: $(grep '^settings' "$work/out")"

# Settings opens the player folder; a scripted run says which instead of opening the system's file manager
"$manager" --user "$work/player" --game "$work/a game" --frames 3 --click page_settings --click open_folder > "$work/out" 2>&1 || fail "the Manager did not run"
has "open folder: $work/player"

# no --game: the program beside the Manager
cp "$manager" "$work/beside/tnfs-launcher"
: > "$work/beside/tnfs"
"$work/beside/tnfs-launcher" --user "$work/player" --frames 3 --click page_settings > "$work/out" 2>&1 || fail "the Manager did not run"
grep -q '^game: .*/beside/tnfs$' "$work/out" || fail "the game beside the Manager was not found"

# as the Windows package names them: the game beside the Manager is "Spirited Drive.exe"
: > "$work/beside/Spirited Drive.exe"
"$work/beside/tnfs-launcher" --user "$work/player" --frames 3 > "$work/out" 2>&1 || fail "the Manager did not run"
grep -q '^game: .*/beside/Spirited Drive\.exe$' "$work/out" || fail "the packaged game beside the Manager was not found"

# the shipped Manager: no row for the hidden pages, L1 and R1 go round the two there are, Play names no tab that is not there, and a dropped zip installs nothing
for page in page_editions page_installed page_catalogue; do
    if "$manager" --user "$work/player" --frames 3 --click "$page" > "$work/out" 2>&1; then fail "the shipped Manager has $page"; fi
    grep -q "no widget '$page'" "$work/out" || fail "the Manager failed for another reason ($page)"
done
for button in r1 l1; do
    "$manager" --user "$work/player" --frames 3 --click "pad:$button" --click "pad:$button" > "$work/out" 2>&1 || fail "the Manager did not run"
    pages=$(sed -n 's/^page: //p' "$work/out" | tr '\n' ' ')
    case "$pages" in *"Settings Play ") ;; *) fail "$button from Play went: $pages" ;; esac
done
"$manager" --user "$work/player" --frames 3 > "$work/out" 2>&1 || fail "the Manager did not run"
! grep -q '^play hint:' "$work/out" || fail "the Play page names a hidden tab: $(grep '^play hint' "$work/out")"
printf 'PK' > "$work/a mod.zip"
"$manager" --user "$work/player" --frames 3 --click "drop:$work/a mod.zip" > "$work/out" 2>&1 || fail "the Manager did not run"
! grep -q '^page: Mods' "$work/out" || fail "a dropped zip opened the hidden Mods page"
[ ! -e "$work/player/mods" ] || fail "a dropped zip was installed with no Mods page"

# a click on a widget that is not there fails the run
if "$manager" --user "$work/player" --frames 3 --click page_nowhere > "$work/out" 2>&1; then fail "a click on nothing passed"; fi
echo "ok"
