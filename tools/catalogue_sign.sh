#!/bin/sh
# Signs the catalogue's FOLDER/index.txt into FOLDER/index.sig, and FOLDER/emergency/index.txt when there is one (docs/modding/catalogue.md). Run by
# whoever holds the key, on their computer. It looks for an OpenSSL with Ed25519 itself (macOS's own has none).
# usage: catalogue_sign.sh KEY.pem [FOLDER]     OPENSSL=/path/to/openssl to say which one
set -eu
key=${1:?usage: catalogue_sign.sh KEY.pem [FOLDER]}
folder=${2:-.}
ssl=${OPENSSL:-}
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
signs() {   # signs OPENSSL: whether it makes an Ed25519 key and signs with it (1.1.1 makes one and has no pkeyutl -rawin)
    "$1" genpkey -algorithm ed25519 -out "$work/probe.pem" >/dev/null 2>&1 &&
        "$1" pkeyutl -sign -rawin -inkey "$work/probe.pem" -in "$work/probe.pem" -out "$work/probe.sig" >/dev/null 2>&1
}
if [ -z "$ssl" ]; then   # every openssl on the PATH, then Homebrew's two places: the first that can sign
    IFS=:
    for dir in $PATH /usr/local/bin /opt/homebrew/bin; do
        if [ -x "$dir/openssl" ] && signs "$dir/openssl"; then ssl=$dir/openssl; break; fi
    done
    unset IFS
fi
[ -n "$ssl" ] || { echo "catalogue_sign: no openssl with Ed25519 found (macOS's own has none): install one, or set OPENSSL to it" >&2; exit 1; }
"$ssl" pkey -in "$key" -pubout -outform DER >"$work/key.der" || { echo "catalogue_sign: $ssl cannot read the key: macOS's openssl has no Ed25519, set OPENSSL" >&2; exit 1; }
tail -c 32 "$work/key.der" >"$work/key.pub"
# only a key the game has built in (active and spare): any other signature is refused by every Manager
known=$(sed -n '/catalogue_public_keys\[/,/^};/p' "$(dirname "$0")/../core/catalogue/catalogue_sig.c" | grep -o '0x[0-9a-f][0-9a-f]' | cut -c3- | tr -d '\n')
mine=$(od -An -v -tx1 "$work/key.pub" | tr -d ' \n')
if [ "${CATALOGUE_ANY_KEY:-0}" != 1 ] && [ "$(echo "$known" | cut -c1-64)" != "$mine" ] && [ "$(echo "$known" | cut -c65-128)" != "$mine" ]; then
    echo "catalogue_sign: this is not one of the catalogue's keys (CATALOGUE_ANY_KEY=1 signs with it all the same, for tests)" >&2
    exit 1
fi
"$ssl" pkey -in "$key" -pubout -out "$work/public.pem"
sign() {   # sign FOLDER: its index.txt into its index.sig, checked
    "$ssl" pkeyutl -sign -rawin -inkey "$key" -in "$1/index.txt" -out "$work/raw.sig"
    "$ssl" pkeyutl -verify -rawin -pubin -inkey "$work/public.pem" -sigfile "$work/raw.sig" -in "$1/index.txt" >/dev/null
    { printf SDS1; "$ssl" dgst -sha256 -binary "$work/key.pub" | head -c 8; cat "$work/raw.sig"; } >"$work/index.sig"
    mv "$work/index.sig" "$1/index.sig"
    echo "signed: $1/index.sig, key id $("$ssl" dgst -sha256 -r "$work/key.pub" | cut -c1-16)"
}
sign "$folder"
[ ! -f "$folder/emergency/index.txt" ] || sign "$folder/emergency"
