#!/bin/sh
# tools/catalogue_index: a folder of zips into the catalogue's index.txt (docs/modding/catalogue.md), as the publisher runs it: every entry's
# fields from its mod.ini and its zip, the serial one more than the previous index's and its withdrawals kept; a zip the reader would refuse,
# or with no licence, writes nothing.
# With --thumbs, each entry's picture (card.png, else preview.png) is written there as <id>-<version>.png and listed; the generic card, a CD
# photo and a picture the Manager would not take are left out.
# usage: catalogue_index_tool.sh TOOL CMAKE STUDIO
set -u
tool=$1
cmake=$2
studio=$3
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
address=https://github.com/example/catalogue/releases/download/

zip_of() {   # ZIP CARD [FILES_INI]
    rm -rf "${work:?}/src"; mkdir -p "$work/src"
    printf '%b' "$2" > "$work/src/mod.ini"
    [ -z "${3:-}" ] || printf '%b' "$3" > "$work/src/files.ini"
    (cd "$work/src" && "$cmake" -E tar cf "$work/$1" --format=zip -- *) || fail "could not zip $1"
}
has() { grep -qxF "$1" "$2" || fail "$2 lacks the line: $1"; }

mkdir -p "$work/zips"
zip_of zips/b-car.zip 'id=b-car\nname=B Car\nversion=1.2\ntype=car\nformat=2\nstem=ZBC\nauthor=Someone\nlicence=CC-BY-4.0\ndescription=A car.\n' \
    'cars/x = cd SIMDATA/X 0000000000000000000000000000000000000000000000000000000000000000\n'
zip_of zips/a-tweak.zip 'id=a-tweak\nname=A Tweak\nversion=1.0\ntype=tweak\nauthor=Someone\nlicence=CC0-1.0\n'

"$tool" "$work/zips" "$address" --date 2027-01-05 --out "$work/index.txt" > "$work/log" 2>&1 || fail "first run: $(cat "$work/log")"
has format=1 "$work/index.txt"
has serial=1 "$work/index.txt"
has date=2027-01-05 "$work/index.txt"
has id=a-tweak "$work/index.txt"
has 'name=B Car' "$work/index.txt"
has type=car "$work/index.txt"
has format=2 "$work/index.txt"
has 'description=A car.' "$work/index.txt"
has requires_cd=yes "$work/index.txt"
has "url=${address}b-car-1.2/b-car.zip" "$work/index.txt"
has "size=$(wc -c < "$work/zips/b-car.zip" | tr -d ' ')" "$work/index.txt"
has "sha256=$("$cmake" -E sha256sum "$work/zips/b-car.zip" | cut -d' ' -f1)" "$work/index.txt"
[ "$(grep -c '^\[entry\]' "$work/index.txt")" = 2 ] || fail "not two entries"
[ "$(grep -n '^id=a-tweak' "$work/index.txt" | cut -d: -f1)" -lt "$(grep -n '^id=b-car' "$work/index.txt" | cut -d: -f1)" ] || fail "not in the zips' order"

printf '\n[withdrawn]\nid=old\nsha256=%s\nreason=Gone.\n' abababababababababababababababababababababababababababababababab >> "$work/index.txt"
"$tool" "$work/zips" "$address" --date 2027-01-06 --previous "$work/index.txt" --out "$work/next.txt" > "$work/log" 2>&1 || fail "second run: $(cat "$work/log")"
has serial=2 "$work/next.txt"
has id=old "$work/next.txt"
has reason=Gone. "$work/next.txt"

zip_of zips/c-bare.zip 'id=c-bare\nname=Bare\nversion=1.0\ntype=tweak\nauthor=Someone\n'
"$tool" "$work/zips" "$address" --date 2027-01-05 --out "$work/none.txt" > "$work/log" 2>&1 && fail "a zip with no licence was taken"
grep -q 'c-bare.zip.*licence' "$work/log" || fail "the refusal does not name the zip and the licence: $(cat "$work/log")"
[ ! -e "$work/none.txt" ] || fail "an index was written over a refused zip"

# BYTES-685: an Edition as a mod is not published yet: the games out there would refuse the whole index
zip_of zips/c-bare.zip 'id=c-ed\nname=Ed\nversion=1.0\ntype=edition\nauthor=Someone\nlicence=CC0-1.0\n'
"$tool" "$work/zips" "$address" --date 2027-01-05 --out "$work/none.txt" > "$work/log" 2>&1 && fail "an edition mod was taken"
grep -q 'c-bare.zip.*edition' "$work/log" || fail "the refusal of an edition does not say so: $(cat "$work/log")"
[ ! -e "$work/none.txt" ] || fail "an index was written over an edition mod"
# with --editions they are listed, and a need the index does not list is named
zip_of zips/c-bare.zip 'id=c-ed\nname=Ed\nversion=1.0\ntype=edition\nauthor=Someone\nlicence=CC0-1.0\nneeds=a-tweak,nowhere\n'
"$tool" "$work/zips" "$address" --editions --date 2027-01-05 --out "$work/editions.txt" > "$work/log" 2>&1 || fail "--editions did not take an edition: $(cat "$work/log")"
grep -q '^type=edition$' "$work/editions.txt" || fail "no edition entry: $(cat "$work/editions.txt")"
grep -q 'needs: c-ed needs nowhere' "$work/log" || fail "a need not listed is not named: $(cat "$work/log")"
! grep -q 'needs a-tweak' "$work/log" || fail "a listed need is named as missing"
! grep -q 'c-bare.zip is format 1' "$work/log" || fail "an edition is warned about CD files"
rm -f "${work:?}/zips/c-bare.zip"

# the pictures
be32() { printf "\\$(printf %03o $(($1 >> 24 & 255)))\\$(printf %03o $(($1 >> 16 & 255)))\\$(printf %03o $(($1 >> 8 & 255)))\\$(printf %03o $(($1 & 255)))"; }
png() {   # OUT WIDTH HEIGHT [TEXT]: a PNG's signature and IHDR, and a tEXt "Source" chunk saying TEXT (checksums are not read)
    { printf '\211PNG\r\n\032\n'; be32 13; printf IHDR; be32 "$2"; be32 "$3"; printf '\010\006\000\000\000'; be32 0
      [ -z "${4:-}" ] || { be32 $((7 + ${#4})); printf 'tEXtSource\000%s' "$4"; be32 0; }; } > "$1"
}
zip_picture() {   # NAME TYPE PICTURE_NAME PICTURE_FILE [PICTURE_NAME PICTURE_FILE]
    rm -rf "${work:?}/src"; mkdir -p "$work/src"
    printf 'id=%s\nname=%s\nversion=1.0\ntype=%s\nauthor=Someone\nlicence=CC0-1.0\n' "$1" "$1" "$2" > "$work/src/mod.ini"
    name=$1; shift 2
    while [ $# -ge 2 ]; do cp "$2" "$work/src/$1"; shift 2; done
    (cd "$work/src" && "$cmake" -E tar cf "$work/pictures/$name.zip" --format=zip -- *) || fail "could not zip $name"
}
mkdir -p "$work/pictures" "$work/thumbs" "$work/generic"
png "$work/card" 309 166
png "$work/track" 208 127
png "$work/view" 512 288
png "$work/wide" 513 100
png "$work/cdphoto" 309 166 "Control Central card of the game's CD"
png "$work/heavy" 309 166
head -c 262144 /dev/urandom >> "$work/heavy"
printf 'not a picture, whatever its name says' > "$work/text"
printf 'id=plain\nname=Plain\nversion=1.0\ntype=car\n' > "$work/generic/mod.ini"
"$studio" car card "$work/generic" --generic > "$work/log" 2>&1 || fail "no generic card: $(cat "$work/log")"
zip_picture car car card.png "$work/card" preview.png "$work/view"
zip_picture track track card.png "$work/track"
zip_picture shown tweak preview.png "$work/view"
zip_picture plain car card.png "$work/generic/card.png"
zip_picture both car card.png "$work/generic/card.png" preview.png "$work/view"
zip_picture cd-photo car card.png "$work/cdphoto"
zip_picture wide tweak preview.png "$work/wide"
zip_picture heavy car card.png "$work/heavy"
zip_picture false tweak preview.png "$work/text"
"$tool" "$work/pictures" "$address" --date 2027-01-05 --thumbs "$work/thumbs" --out "$work/pictures.txt" > "$work/log" 2>&1 || fail "with pictures: $(cat "$work/log")"
got=$(ls "$work/thumbs" | tr '\n' ' ')
[ "$got" = "both-1.0.png car-1.0.png shown-1.0.png track-1.0.png " ] || fail "the pictures written: $got"
cmp -s "$work/thumbs/car-1.0.png" "$work/card" || fail "a car's picture is its card"
cmp -s "$work/thumbs/both-1.0.png" "$work/view" || fail "a car with the generic card shows its preview"
has "thumb_url=${address}car-1.0/car-1.0.png" "$work/pictures.txt"
has "thumb_size=$(wc -c < "$work/card" | tr -d ' ')" "$work/pictures.txt"
has "thumb_sha256=$("$cmake" -E sha256sum "$work/card" | cut -d' ' -f1)" "$work/pictures.txt"
[ "$(grep -c '^thumb_url=' "$work/pictures.txt")" = 4 ] || fail "not four pictures listed"
for name in wide heavy false; do grep -q "warning: $name.zip" "$work/log" || fail "nothing said of $name's picture: $(cat "$work/log")"; done
"$tool" "$work/pictures" "$address" --date 2027-01-05 --out "$work/bare.txt" > "$work/log" 2>&1 || fail "without --thumbs: $(cat "$work/log")"
grep -q '^thumb_' "$work/bare.txt" && fail "pictures listed with nowhere to put them"

[ "$failures" -eq 0 ] && echo "catalogue_index_tool: ok"
exit $((failures != 0))
