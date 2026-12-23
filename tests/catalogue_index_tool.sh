#!/bin/sh
# tools/catalogue_index: a folder of zips into the catalogue's index.txt (docs/modding/catalogue.md), as the publisher runs it: every entry's
# fields from its mod.ini and its zip, the serial one more than the previous index's and its withdrawals kept; a zip the reader would refuse,
# or with no licence, writes nothing.
# usage: catalogue_index_tool.sh TOOL CMAKE
set -u
tool=$1
cmake=$2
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

[ "$failures" -eq 0 ] && echo "catalogue_index_tool: ok"
exit $((failures != 0))
