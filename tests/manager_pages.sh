#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Spirited Drive Manager, headless: it opens on Play, which says what to do, each row of the menu opens its page, and Setup shows the player folder (--user, as in the game;
# its button opens it) and the game's program: --game, else the tnfs beside the Manager.
# It is drawn in the game's reds, not Dear ImGui's blue.
# A plain build's Manager has Play and Setup, with Editions, Mods and Catalogue hidden. With `all`, the first program has every page, as a release with them on
# (TNFS_CATALOGUE, TNFS_CONTENT_PAGES) ships it: the same checks, and each of the three opens and the menu fits.
# usage: manager_pages.sh <tnfs-launcher> <repo> <tnfs-launcher-content> [all]
set -eu
manager=$1
content=$3
pages_on=${4:-}
# the menu's rows shrink more at the smallest window when it has more of them
small_factor=0.80
[ "$pages_on" != all ] || small_factor=0.67
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_manager.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
has() { grep -qxF "$1" "$work/out" || fail "no line '$1'"; }

mkdir "$work/player" "$work/beside"
printf 'profile=restomod\n' > "$work/player/port.cfg"   # these check Restomod's editions; a fresh install is Restored
: > "$work/a game"
"$content" --data "$work" --user "$work/player" --game "$work/a game" --frames 3 \
    --click page_editions --click page_installed --click page_setup --click page_play > "$work/out" 2>&1 || fail "the Manager did not run"
pages=$(sed -n 's/^page: //p' "$work/out" | tr '\n' ' ')
[ "$pages" = "Drive Editions Mods Setup Drive " ] || fail "the pages were: $pages"
has "player folder: $work/player"
has "game: $work/a game"
# the style follows the display's scale: 1 here (no display asks for more)
has "display scale: 1.00"
# a PC's window floats; a handheld's (here forced) covers the screen
has "window: floating"
TNFS_HANDHELD=1 "$manager" --data "$work" --user "$work/player" --frames 3 > "$work/out" 2>&1 || fail "the Manager did not run full screen"
has "window: full screen"
"$content" --data "$work" --user "$work/player" --game "$work/a game" --frames 3 > "$work/out" 2>&1 || fail "the Manager did not run"
# the brand's two faces are in: a font that did not load would say MISSING (and the Manager would not open)
has "font: body Atkinson Hyperlegible 15, titles Copperplate CC 24"
has "art: background 1920x1280"

# the window the player sees: the game's red on it, no blue
"$manager" --data "$work" --user "$work/player" --frames 3 --shot "$work/play.png" > "$work/out" 2>&1 || fail "the Manager did not take a picture"
python3 -I - "$2/tools" "$work/play.png" >> "$work/out" 2>&1 <<'EOF' || fail "the window is not drawn in the game's reds"
import sys
sys.path.insert(0, sys.argv[1])
from rgb_image import Image
pic = Image.open(sys.argv[2])
w, h = pic.size
pixels = [pic.getpixel((x, y)) for y in range(h) for x in range(w)]
# the art is really drawn (a software renderer draws nothing of a triangle too large): the cream rule under the header
# the header's rule, in the red of the BYTES&RUST letters
rule = pic.getpixel((w // 2, 85))
if not (rule[0] > 160 and rule[1] < 60 and rule[2] < 50):
    sys.exit(f"the header's red rule is not there: {rule}")
side = pic.getpixel((w - 8, h // 2))   # the margin at the panel's right, under no shade: the art, not black
if not (side[0] > 40 and side[0] > 2 * side[1]):
    sys.exit(f"the art is not beside the panel: {side}")
red = sum(1 for r, g, b in pixels if r > 80 and r > 2 * g and r > 2 * b)
blue = sum(1 for r, g, b in pixels if b > 80 and b > r + 40)
print("red pixels %d, blue pixels %d" % (red, blue))
sys.exit(0 if red > 500 and blue == 0 else 1)
EOF

# a window pulled narrow or low stops at the design's size, so the text does not shrink
"$content" --data "$work" --user "$work/player" --frames 3 --click size:400x800 > "$work/out" 2>&1 || fail "the Manager did not resize"
has "window size: 640x800"
"$content" --data "$work" --user "$work/player" --frames 3 --click size:400x300 > "$work/out" 2>&1 || fail "the Manager did not resize"
has "window size: 640x480"
"$content" --data "$work" --user "$work/player" --frames 3 --click size:1400x300 > "$work/out" 2>&1 || fail "the Manager did not resize"
has "window size: 1400x480"

# Setup: OPEN on the player data and the game, CHANGE on the player data and the game (a shaded one does nothing when clicked)
"$content" --data "$work" --user "$work/player" --game "$work/a game" --frames 3 --click page_setup --click setup_open_game --click setup_choose_game --click setup_open_user --click setup_change_user > "$work/out" 2>&1 || fail "a row of Setup lacks its OPEN or its CHANGE"
! grep -q '^choose:' "$work/out" || fail "a shaded button did something: $(grep '^choose:' "$work/out")"

# Play: the profile and its explanation side by side, also at the smallest window (640x480); there the header drops the logo that would not fit beside BYTES&RUST
"$content" --data "$work" --user "$work/player" --frames 3 > "$work/out" 2>&1 || fail "the Manager did not run"
has "play layout: 2 columns"
has "menu factor: 1.00"
"$manager" --data "$work" --user "$work/player" --frames 3 --click size:640x480 --shot "$work/small.png" > "$work/out" 2>&1 || fail "the Manager did not take a picture at 640x480"
has "play layout: 2 columns"
has "menu factor: $small_factor"
python3 -I - "$2/tools" "$work/small.png" >> "$work/out" 2>&1 <<'EOF' || fail "the narrow header is not as it should be"
import sys
sys.path.insert(0, sys.argv[1])
from rgb_image import Image
pic = Image.open(sys.argv[2])
w, h = pic.size
if (w, h) != (640, 480):
    sys.exit(f"the picture is {w}x{h}")
for y in (10, 30, 50, 70):
    row = [pic.getpixel((x, y)) for x in range(430, 630)]
    spread = max(max(p[c] for p in row) - min(p[c] for p in row) for c in range(3))
    if spread > 40:   # the header carries a soft texture (spread ~17); the logo is far brighter
        sys.exit(f"row {y} right of the words varies by {spread}: the logo is still there")
# BYTES&RUST is: its red letters
letters = sum(1 for x in range(20, 400) for y in range(15, 65) if pic.getpixel((x, y))[0] > 160 and pic.getpixel((x, y))[1] < 60)
if letters < 2000:
    sys.exit(f"BYTES&RUST is not in the header ({letters} red pixels)")
EOF
"$manager" --data "$work" --user "$work/player" --frames 3 --shot "$work/play.png" > "$work/out" 2>&1 || fail "the Manager did not take a picture"
python3 -I - "$2/tools" "$work/play.png" >> "$work/out" 2>&1 <<'EOF' || fail "the header lost its logo at the design's size"
import sys
sys.path.insert(0, sys.argv[1])
from rgb_image import Image
pic = Image.open(sys.argv[2])
row = [pic.getpixel((x, 42)) for x in range(700, 940)]
if max(p[0] for p in row) - min(p[0] for p in row) < 60:
    sys.exit("no logo at the right of the header")
EOF

# a window pulled wide: the header between the words and the logo is plain, with no relief repeated in it
"$manager" --data "$work" --user "$work/player" --frames 3 --click size:1800x700 --shot "$work/wide.png" > "$work/out" 2>&1 || fail "the Manager did not take a wide picture"
python3 -I - "$2/tools" "$work/wide.png" >> "$work/out" 2>&1 <<'EOF' || fail "the stretched header is not plain"
import sys
sys.path.insert(0, sys.argv[1])
from rgb_image import Image
pic = Image.open(sys.argv[2])
w, h = pic.size
for y in (5, 20, 42, 60, 78):
    row = [pic.getpixel((x, y)) for x in range(520, w - 500)]
    spread = max(max(p[c] for p in row) - min(p[c] for p in row) for c in range(3))
    if spread > 6:
        sys.exit(f"row {y} of the stretched header varies by {spread}")
EOF

# the page's big name ends before the page's panel, which is drawn over it: EDITIONS is wider than the menu at the full size
for size in 960x640 640x480 1800x700; do
    "$content" --data "$work" --user "$work/player" --frames 3 --click "size:$size" --click page_editions > "$work/out" 2>&1 || fail "the Manager did not run"
    ends=$(sed -n 's/^heading ends: //p' "$work/out" | tail -1)
    starts=$(sed -n 's/^panel starts: //p' "$work/out" | tail -1)
    [ -n "$ends" ] && [ -n "$starts" ] && [ "$ends" -le "$starts" ] || fail "at $size the page's name ends at $ends, under the panel that starts at $starts"
done

# the menu with every page fits above the status block, EXIT included, and its names inside its column, which is no wider than they need when the rows shrink
fits() {   # PROGRAM SIZE
    size=$2
    "$1" --data "$work" --user "$work/player" --frames 3 --click "size:$size" > "$work/out" 2>&1 || fail "the Manager did not run at $size"
    menu=$(sed -n 's/^menu column: //p' "$work/out" | tail -1)
    python3 -I - "$size" "$menu" "$pages_on" <<'EOF' || fail "the menu at $size: $menu"
import sys
size = sys.argv[1]
column, names_end, exit_bottom, footer = (float(v) for v in sys.argv[2].split("|"))
if exit_bottom > footer:
    sys.exit("EXIT is under the status block")
if names_end > column - 4:
    sys.exit("a name reaches out of the column")
if size == "960x640" and sys.argv[3] != "all" and abs(column - 216) > 1:
    sys.exit("the column changed at the design size")
if size == "640x480" and column > 170:
    sys.exit("the column is wider than its names need")
EOF
}
for size in 640x480 960x480 800x600 960x640; do
    if [ "$pages_on" = all ]; then fits "$manager" "$size"; else fits "$content" "$size"; fi
done

# the Mods page says where mods are used
"$content" --data "$work" --user "$work/player" --frames 3 --click page_installed > "$work/out" 2>&1 || fail "the Manager did not run"
has "mods note: Mods are used in Restomod's editions; Stock and Restored load none."
"$content" --data "$work" --user "$work/player" --frames 3 --click page_setup > "$work/out" 2>&1 || fail "the Manager did not run"
! grep -q '^mods note:' "$work/out" || fail "the Mods note is on another page"

# under the Play page, three links to the project; a scripted run says the address instead of opening the browser, and sends nothing
for link in "report_link https://github.com/BytesNRust/spirited-drive/issues/new/choose" \
            "feedback_link https://github.com/BytesNRust/spirited-drive/discussions" \
            "star_link https://github.com/BytesNRust/spirited-drive"; do
    "$manager" --data "$work" --user "$work/player" --frames 3 --click "${link%% *}" > "$work/out" 2>&1 || fail "the Play page has no ${link%% *}"
    has "open page: ${link#* }"
done

# the status block says what is there and what Play would start; a missing value is a dash, and the edition is Restomod's only
"$manager" --data "$work" --user "$work/player" --game "$work/a game" --frames 3 > "$work/out" 2>&1 || fail "the Manager did not run"
grep -qE '^status: (Installed|Not installed)\|[0-9][^|]*\|Restomod '\''26\|Standard$' "$work/out" || fail "the status block: $(grep '^status' "$work/out")"
"$manager" --data "$work" --user "$work/player" --game "$work/a game" --frames 3 --click mode_stock > "$work/out" 2>&1 || fail "the Manager did not run"
last=$(grep '^status: ' "$work/out" | tail -1)
case "$last" in *"|Stock '96|—") ;; *) fail "Stock in the status block: $last" ;; esac
"$manager" --data "$work" --user "$work/player" --game "" --frames 3 > "$work/out" 2>&1 || fail "the Manager did not run"
grep -qE '^status: [^|]*\|—\|' "$work/out" || fail "with no game the version is not a dash: $(grep '^status' "$work/out")"

# PLAY is the largest word, at the bottom right of the page, above the status block; the links are below it
"$manager" --data "$work" --user "$work/player" --game "$work/a game" --frames 3 > "$work/out" 2>&1 || fail "the Manager did not run"
line=$(sed -n 's/^play button: //p' "$work/out" | head -1)
[ -n "$line" ] || fail "the Play button was not drawn"
link=$(sed -n 's/^report link: //p' "$work/out" | head -1)
[ -n "$link" ] || fail "no report link"
python3 -I - "$line" "$link" <<'EOF2' || fail "PLAY is not big at the bottom right above the links: $line / $link"
import sys
x, y, w, h = (float(v) for v in sys.argv[1].split("|"))
lx, ly, lw, lh = (float(v) for v in sys.argv[2].split("|"))
ok = 900 <= x + w <= 960 - 12 and w >= 180 and h >= 70 and y > 340 and y + h <= 470 and ly >= 472 and ly + lh <= 640 and 900 <= lx + lw <= 948
sys.exit(0 if ok else 1)
EOF2

# Setup says the state of the game program: found with the version, missing, or not found
"$manager" --data "$work" --user "$work/player" --game "$work/a game" --frames 3 --click page_setup > "$work/out" 2>&1 || fail "the Manager did not run"
grep -q '^game program: Game found\. Version [0-9]' "$work/out" || fail "Setup does not say the game was found: $(grep '^game program' "$work/out")"
"$manager" --data "$work" --user "$work/player" --game "$work/no such game" --frames 3 --click page_setup > "$work/out" 2>&1 || fail "the Manager did not run"
grep -q '^game program: That file is missing' "$work/out" || fail "Setup does not say the file is missing: $(grep '^game program' "$work/out")"

# Setup opens the player folder; a scripted run says which instead of opening the system's file manager
"$manager" --data "$work" --user "$work/player" --game "$work/a game" --frames 3 --click page_setup --click setup_open_user > "$work/out" 2>&1 || fail "the Manager did not run"
has "open folder: $work/player"

# no --game: the program beside the Manager
cp "$manager" "$work/beside/tnfs-launcher"
: > "$work/beside/tnfs"
"$work/beside/tnfs-launcher" --data "$work" --user "$work/player" --frames 3 --click page_setup > "$work/out" 2>&1 || fail "the Manager did not run"
grep -q '^game: .*/beside/tnfs$' "$work/out" || fail "the game beside the Manager was not found"

# as the Windows package names them: the game beside the Manager is "Spirited Drive.exe"
: > "$work/beside/Spirited Drive.exe"
"$work/beside/tnfs-launcher" --data "$work" --user "$work/player" --frames 3 > "$work/out" 2>&1 || fail "the Manager did not run"
grep -q '^game: .*/beside/Spirited Drive\.exe$' "$work/out" || fail "the packaged game beside the Manager was not found"

if [ "$pages_on" != all ]; then
# the shipped Manager: no row for the hidden pages, L1 and R1 go round the two there are, Play names no tab that is not there, and a dropped zip installs nothing
for page in page_editions page_installed page_catalogue; do
    if "$manager" --data "$work" --user "$work/player" --frames 3 --click "$page" > "$work/out" 2>&1; then fail "the shipped Manager has $page"; fi
    grep -q "no widget '$page'" "$work/out" || fail "the Manager failed for another reason ($page)"
done
for round in "r1 Drive Setup Drive Setup " "l1 Drive Setup Drive Setup "; do
    button=${round%% *}
    "$manager" --data "$work" --user "$work/player" --frames 3 --click "pad:$button" --click "pad:$button" --click "pad:$button" > "$work/out" 2>&1 || fail "the Manager did not run"
    pages=$(sed -n 's/^page: //p' "$work/out" | tr '\n' ' ')
    [ "$pages" = "${round#* }" ] || fail "$button from Play went: $pages"
done
"$manager" --data "$work" --user "$work/player" --frames 3 > "$work/out" 2>&1 || fail "the Manager did not run"
! grep -q '^play hint:' "$work/out" || fail "the Play page names a hidden tab: $(grep '^play hint' "$work/out")"
printf 'PK' > "$work/a mod.zip"
"$manager" --data "$work" --user "$work/player" --frames 3 --click "drop:$work/a mod.zip" > "$work/out" 2>&1 || fail "the Manager did not run"
! grep -q '^page: Mods' "$work/out" || fail "a dropped zip opened the hidden Mods page"
[ ! -e "$work/player/mods" ] || fail "a dropped zip was installed with no Mods page"
else
    # every page: each opens from its row, and a dropped zip opens Mods
    "$manager" --data "$work" --user "$work/player" --frames 3 --click page_catalogue --click page_editions --click page_installed > "$work/out" 2>&1 || fail "a page did not open"
    pages=$(sed -n 's/^page: //p' "$work/out" | tr '\n' ' ')
    [ "$pages" = "Drive Catalogue Editions Mods " ] || fail "the pages were: $pages"
    printf 'PK' > "$work/a mod.zip"
    "$manager" --data "$work" --user "$work/player" --frames 3 --click "drop:$work/a mod.zip" > "$work/out" 2>&1 || fail "the Manager did not run"
    has "page: Mods"
fi

# Drive: the boxes never reach DRIVE's letters, the profiles' box grows with the window, and an edition's long name is cut with "..." before the list's arrow
mkdir -p "$work/drive/editions"
printf 'profile=restomod\n' > "$work/drive/port.cfg"
printf 'name=New Edition\ncars=rx7\ntracks=city\n' > "$work/drive/editions/new.ini"
printf 'name=WWWWWWWWWWWW\ncars=rx7\ntracks=city\n' > "$work/drive/editions/wide.ini"
for size in 960x640 960x480 640x480 800x600 1280x800 1800x700; do
    for edition in new wide; do
        "$content" --data "$work" --user "$work/drive" --game "$work/a game" --frames 3 --click "size:$size" --click edition --click "edition_$edition" \
            > "$work/out" 2>&1 || fail "the Manager did not run at $size"
        boxes=$(sed -n 's/^drive boxes: //p' "$work/out" | tail -1)
        name=$(sed -n 's/^edition shown: //p' "$work/out" | tail -1)
        python3 -I - "$size" "$edition" "$boxes" "$name" <<'EOF' || fail "the Drive page at $size with '$edition': boxes $boxes, name $name"
import sys
size, edition, boxes, name = sys.argv[1:]
panel, left, about, about_right, letters, letters_left = (float(v) for v in boxes.split("|"))
shown, end, triangle = name.split("|")
if not (about <= letters - 11.5 or about_right <= letters_left - 11.5):
    sys.exit("the explanation's box reaches DRIVE")
if size in ("960x640", "640x480") and abs(panel - 240) > 0.5:
    sys.exit("the profiles' box is not 240")
if size in ("1280x800", "1800x700") and not panel > 260:
    sys.exit("the profiles' box did not grow")
if size == "960x640" and (abs(left - 388) > 0.5 or abs(about - 388) > 0.5):
    sys.exit("at the design size both boxes end at 388")
if float(end) > float(triangle) - 9.5:
    sys.exit("the name reaches the arrow")
if edition == "new" and shown != "NEW EDITION":
    sys.exit("a name with room is cut")
if edition == "wide" and size == "960x640" and not (shown.endswith("...") and shown.startswith("WWW")):
    sys.exit("twelve W are not cut with ...")
EOF
    done
done

# a click on a widget that is not there fails the run
if "$manager" --data "$work" --user "$work/player" --frames 3 --click page_nowhere > "$work/out" 2>&1; then fail "a click on nothing passed"; fi
echo "ok"
