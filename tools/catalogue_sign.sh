#!/bin/sh
# Signs the catalogue's FOLDER/index.txt into FOLDER/index.sig (docs/modding/catalogue.md). Run by whoever holds the key, on their computer.
# usage: catalogue_sign.sh KEY.pem [FOLDER]     OPENSSL=/path/to/openssl for another one than the PATH's
set -eu
key=${1:?usage: catalogue_sign.sh KEY.pem [FOLDER]}
folder=${2:-.}
ssl=${OPENSSL:-openssl}
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
"$ssl" pkey -in "$key" -pubout -outform DER >"$work/key.der" || { echo "catalogue_sign: $ssl cannot read the key: macOS's openssl has no Ed25519, set OPENSSL" >&2; exit 1; }
tail -c 32 "$work/key.der" >"$work/key.pub"
# only a key the game has built in (active and spare): any other signature is refused by every Manager
known=$(sed -n '/catalogue_public_keys\[/,/^};/p' "$(dirname "$0")/../core/catalogue/catalogue_sig.c" | grep -o '0x[0-9a-f][0-9a-f]' | cut -c3- | tr -d '\n')
mine=$(od -An -v -tx1 "$work/key.pub" | tr -d ' \n')
if [ "${CATALOGUE_ANY_KEY:-0}" != 1 ] && [ "$(echo "$known" | cut -c1-64)" != "$mine" ] && [ "$(echo "$known" | cut -c65-128)" != "$mine" ]; then
    echo "catalogue_sign: this is not one of the catalogue's keys (CATALOGUE_ANY_KEY=1 signs with it all the same, for tests)" >&2
    exit 1
fi
"$ssl" pkeyutl -sign -rawin -inkey "$key" -in "$folder/index.txt" -out "$work/raw.sig"
"$ssl" pkey -in "$key" -pubout -out "$work/public.pem"
"$ssl" pkeyutl -verify -rawin -pubin -inkey "$work/public.pem" -sigfile "$work/raw.sig" -in "$folder/index.txt" >/dev/null
{ printf SDS1; "$ssl" dgst -sha256 -binary "$work/key.pub" | head -c 8; cat "$work/raw.sig"; } >"$work/index.sig"
mv "$work/index.sig" "$folder/index.sig"
echo "signed: $folder/index.sig, key id $("$ssl" dgst -sha256 -r "$work/key.pub" | cut -c1-16)"
