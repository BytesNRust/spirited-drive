#!/bin/sh
# The macOS release is signed with the Developer ID and notarized (2026-12-01). Checked here, with no Apple account and no network:
#  - release.yml: build-macos takes the environment "release" (the secrets); the keychain is made before packaging, the package is signed with the identity,
#    the DMG is notarized after it, its checksum taken after stapling (stapling changes the DMG), the keychain and API key removed even after a failure;
#  - package_macos.sh: hardened runtime and timestamp with SIGN_IDENTITY, ad hoc without it (Build Test and dev Macs);
#  - notarize_macos.sh, with made-up xcrun/codesign/spctl/hdiutil: an accepted submission is stapled and checked; a refused one prints Apple's log, is not
#    stapled and fails;
#  - macos_signing_keychain.sh: a missing secret fails before any keychain is made; on a Mac, a real keychain: a .p12 that already holds Apple's G2
#    intermediate (the import would say "already exists") and one without it both make the keychain, a G2 file that cannot be imported fails.
# usage: tests/macos_signing.sh <repo root>      Where there is no plutil (not a Mac) the notarize part is skipped.
set -u
repo=$1
# the CI's names (tests/ci/workflows.txt, tools/ci_name.sh): a rename is made there, not in this script
name() { sh "$repo/tools/ci_name.sh" "$1"; }
wf_release=$(name release_workflow) &&
    wf_build_test=$(name build_test_workflow) || { echo "macos_signing: tests/ci/workflows.txt lacks a name" >&2; exit 2; }
fails=0
fail() { echo "FAIL: $*" >&2; fails=$((fails + 1)); }
rel=$repo/.github/workflows/${wf_release}
pk=$repo/tools/package_macos.sh

# --- release.yml: build-macos job only
job=$(awk '/^  build-macos:/ {f=1; print; next} f && /^  [a-z]/ {exit} f' "$rel")
printf '%s\n' "$job" | grep -q '^    environment: release$' || fail "build-macos does not use the environment release"
line() { printf '%s\n' "$job" | grep -n -- "$1" | head -1 | cut -d: -f1; }
printf '%s\n' "$job" | grep -q 'for app in "dist/Spirited Drive.app" "dist/Spirited Drive Manager.app"' || fail "the Manager's signature is not checked like the game's"
kc=$(line 'macos_signing_keychain.sh create')
pkg=$(line 'tools/package_macos.sh build/rel dist')
nt=$(line 'tools/notarize_macos.sh')
sum=$(line 'shasum -a 256')
del=$(line 'macos_signing_keychain.sh delete')
up=$(line 'actions/upload-artifact')
for v in kc pkg nt sum del up; do eval "[ -n \"\$$v\" ]" || fail "build-macos has no step for $v"; done
if [ -n "$kc$pkg$nt$sum$del$up" ] && [ "$fails" = 0 ]; then
    [ "$kc" -lt "$pkg" ] || fail "the keychain is made after packaging"
    [ "$pkg" -lt "$nt" ] || fail "notarization comes before packaging"
    [ "$nt" -lt "$sum" ] || fail "the checksum is taken before stapling"
    [ "$sum" -lt "$up" ] || fail "the DMG is uploaded before its checksum"
    [ "$(printf '%s\n' "$job" | grep -c 'shasum -a 256')" = 1 ] || fail "the DMG's checksum is taken more than once"
fi
printf '%s\n' "$job" | grep -q '^    needs: .*on-main' || fail "build-macos signs before on-main has checked that the tag is on main"
# one needs: key (a second one is a duplicate key: GitHub refuses the workflow, a YAML reader may keep only the last)
[ "$(printf '%s\n' "$job" | grep -c '^    needs:')" = 1 ] || fail "build-macos has more than one needs: key"
# the step that deletes the keychain (from its "- name:" to the next) runs always
printf '%s\n' "$job" | awk '/^      - / {s=""} {s=s $0 "\n"} /macos_signing_keychain.sh delete/ {print s; exit}' | grep -q 'if: always()' \
    || fail "the keychain is not removed after a failed step"
printf '%s\n' "$job" | grep -q 'SIGN_IDENTITY: ${{ secrets.MACOS_SIGN_IDENTITY }}' || fail "the package is not signed with MACOS_SIGN_IDENTITY"
grep -q 'environment: release' "$repo/.github/workflows/${wf_build_test}" && fail "Build Test asks for the signing secrets (it must stay ad hoc)"

# --- package_macos.sh: the two ways it signs
grep -q 'codesign --force --timestamp --sign "$SIGN_IDENTITY" "$@"' "$pk" || fail "package_macos.sh does not sign with the identity and a timestamp"
grep -q 'signed_with_id --options runtime "$1"' "$pk" || fail "package_macos.sh does not sign with hardened runtime"
grep -q 'codesign --force --sign - ' "$pk" || fail "package_macos.sh lost the ad hoc signature for builds without an identity"
grep -q 'signed_with_id "$DMG"' "$pk" || fail "package_macos.sh does not sign the DMG"

# --- macos_signing_keychain.sh: no secret, no keychain
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
mkdir "$work/bin"
printf '#!/bin/sh\necho "security $*" >> "%s/calls"\n' "$work" > "$work/bin/security"
chmod +x "$work/bin/security"
if env -u MACOS_CERT_P12_BASE64 PATH="$work/bin:$PATH" MACOS_CERT_PASSWORD=x SIGN_IDENTITY=x \
       sh "$repo/tools/macos_signing_keychain.sh" create "$work/k.keychain-db" > /dev/null 2> "$work/err"; then
    fail "the keychain was made without MACOS_CERT_P12_BASE64"
fi
grep -q MACOS_CERT_P12_BASE64 "$work/err" || fail "a missing certificate secret is not named"
[ ! -f "$work/calls" ] || fail "security ran before the secrets were checked"

# a whole create with made-up security/curl/shasum: the search list gets the new keychain first, then each listed path as one word (a space in it too)
mkdir "$work/kbin"
printf '#!/bin/sh\nfor a in "$@"; do printf "[%%s]" "$a"; done >> "%s/kcalls"; echo >> "%s/kcalls"\ncase "$*" in\n  "list-keychains -d user") printf "    \\"/k/login.keychain-db\\"\\n    \\"/k/a b.keychain-db\\"\\n" ;;\n  find-identity*) echo "  1) ABC \\"Developer ID Application: T (TEAM)\\"" ;;\nesac\n' "$work" "$work" > "$work/kbin/security"
printf '#!/bin/sh\nwhile [ $# -gt 1 ]; do [ "$1" = -o ] && : > "$2"; shift; done\n' > "$work/kbin/curl"
printf '#!/bin/sh\ncat > /dev/null\n' > "$work/kbin/shasum"
chmod +x "$work/kbin/"*
if env PATH="$work/kbin:$PATH" MACOS_CERT_P12_BASE64="$(printf 'p12' | base64)" MACOS_CERT_PASSWORD=pw SIGN_IDENTITY="Developer ID Application: T (TEAM)" \
       sh "$repo/tools/macos_signing_keychain.sh" create "$work/new.keychain-db" > /dev/null 2> "$work/kerr"; then
    grep -qxF "[list-keychains][-d][user][-s][$work/new.keychain-db][/k/login.keychain-db][/k/a b.keychain-db]" "$work/kcalls" \
        || fail "the search list is not the new keychain then the old ones, one word each: $(grep -F -- '-s' "$work/kcalls")"
    grep -q '^\[set-key-partition-list\]' "$work/kcalls" || fail "codesign is not allowed to use the key without a prompt"
else
    fail "create failed with every secret given: $(cat "$work/kerr")"
fi
if env PATH="$work/kbin:$PATH" MACOS_CERT_P12_BASE64="$(printf 'p12' | base64)" MACOS_CERT_PASSWORD=pw SIGN_IDENTITY="Developer ID Application: Other (XXXX)" \
       sh "$repo/tools/macos_signing_keychain.sh" create "$work/new.keychain-db" > /dev/null 2> "$work/kerr"; then
    fail "create passed with an identity the certificate does not hold"
fi
grep -q 'Other' "$work/kerr" && fail "the identity's name reached the log"

# --- the G2 intermediate already in the .p12: a real keychain (a Mac only) with a made-up CA, intermediate and codeSigning leaf. security is wrapped: the search
# list is left alone and find-identity says the identity is valid (a made-up CA is not trusted); everything else, import included, is the real one.
keychain_part() {
k=$work/real
mkdir "$k" "$k/bin"
printf '#!/bin/sh\ncase "$1" in\n  list-keychains) exit 0 ;;\n  find-identity) echo "  1) ABC \\"Developer ID Application: T (TEAM)\\"" ;;\n  *) exec /usr/bin/security "$@" ;;\nesac\n' > "$k/bin/security"
chmod +x "$k/bin/security"
ossl() { openssl "$@" > /dev/null 2>&1; }
ossl req -x509 -newkey rsa:2048 -nodes -keyout "$k/ca.key" -out "$k/ca.pem" -subj "/CN=Test Root" -days 2 || { fail "openssl could not make a CA"; return; }
ossl req -newkey rsa:2048 -nodes -keyout "$k/int.key" -out "$k/int.csr" -subj "/CN=Test Intermediate"
printf 'basicConstraints=critical,CA:TRUE\nkeyUsage=keyCertSign,cRLSign\n' > "$k/int.ext"
ossl x509 -req -in "$k/int.csr" -CA "$k/ca.pem" -CAkey "$k/ca.key" -CAcreateserial -out "$k/int.pem" -days 2 -extfile "$k/int.ext"
ossl req -newkey rsa:2048 -nodes -keyout "$k/leaf.key" -out "$k/leaf.csr" -subj "/CN=Test Leaf"
printf 'keyUsage=digitalSignature\nextendedKeyUsage=codeSigning\n' > "$k/leaf.ext"
ossl x509 -req -in "$k/leaf.csr" -CA "$k/int.pem" -CAkey "$k/int.key" -CAcreateserial -out "$k/leaf.pem" -days 2 -extfile "$k/leaf.ext"
openssl x509 -in "$k/int.pem" -outform der -out "$k/g2.cer" 2> /dev/null
printf "not a certificate" > "$k/broken.cer"
p12() {   # p12 NAME [certfile]: the legacy encryption macOS security reads
    openssl pkcs12 -export -inkey "$k/leaf.key" -in "$k/leaf.pem" ${2:+-certfile "$2"} -out "$k/$1.p12" -passout pass:pw \
        -keypbe PBE-SHA1-3DES -certpbe PBE-SHA1-3DES -macalg sha1 > /dev/null 2>&1 && base64 < "$k/$1.p12" | tr -d '\n'
}
with=$(p12 with "$k/int.pem") || with=
without=$(p12 without) || without=
[ -n "$with" ] && [ -n "$without" ] || { fail "openssl could not pack the p12"; return; }
digest() { shasum -a 256 "$1" | cut -d' ' -f1; }
sk=$k/test.keychain-db
create() {   # create P12_BASE64 G2_FILE: the keychain is deleted at the end, whatever happened
    env PATH="$k/bin:$PATH" MACOS_CERT_P12_BASE64="$1" MACOS_CERT_PASSWORD=pw SIGN_IDENTITY="Developer ID Application: T (TEAM)" \
        G2_URL="file://$2" G2_SHA256="$(digest "$2")" sh "$repo/tools/macos_signing_keychain.sh" create "$sk" > "$k/out" 2> "$k/err"
    rc=$?
    env PATH="$k/bin:$PATH" sh "$repo/tools/macos_signing_keychain.sh" delete "$sk"
    return $rc
}
create "$with" "$k/g2.cer" || fail "a .p12 that already holds the G2 intermediate failed create: $(cat "$k/err")"
[ ! -e "$sk" ] || fail "the keychain was not deleted (p12 with the intermediate)"
create "$without" "$k/g2.cer" || fail "a .p12 without the G2 intermediate failed create: $(cat "$k/err")"
[ ! -e "$sk" ] || fail "the keychain was not deleted (p12 without the intermediate)"
if create "$without" "$k/broken.cer"; then fail "a G2 file that cannot be imported passed create"; fi
[ ! -e "$sk" ] || fail "the keychain was not deleted (broken import)"
}
if [ "$(uname)" = Darwin ] && command -v openssl > /dev/null 2>&1; then
    keychain_part
else
    echo "SKIPPED-PART: macos_signing: no macOS keychain here, the real-keychain part is left out"
fi

# --- notarize_macos.sh with made-up tools
# (a Mac only: notarize_macos.sh reads Apple's answer with plutil). Without plutil the rest of the test still counts; tests/ci/skipped-parts.txt lists it for linux
notarize_part() {
calls=$work/calls
for t in codesign spctl; do
    printf '#!/bin/sh\necho "%s $*" >> "%s"\n' "$t" "$calls" > "$work/bin/$t"
done
# hdiutil attach: the mount point gets the app
printf '#!/bin/sh\necho "hdiutil $*" >> "%s"\nif [ "$1" = attach ]; then while [ $# -gt 0 ]; do [ "$1" = -mountpoint ] && mkdir -p "$2/Spirited Drive.app"; shift; done; fi\n' "$calls" > "$work/bin/hdiutil"
# xcrun notarytool submit prints the answer in $NOTARY_STATUS; "none": no answer at all (the network failed), exit 1
printf '#!/bin/sh\necho "xcrun $*" >> "%s"\nif [ "$2" = submit ]; then [ "$NOTARY_STATUS" = none ] && exit 1; printf "{\\"id\\":\\"abc-123\\",\\"status\\":\\"%%s\\"}\\n" "$NOTARY_STATUS"; fi\n' "$calls" > "$work/bin/xcrun"
chmod +x "$work/bin/"*
: > "$work/game.dmg"
: > "$work/AuthKey.p8"
notarize() { rm -f "$calls"; env PATH="$work/bin:$PATH" NOTARY_STATUS="$1" NOTARY_RETRY_WAIT=0 APPLE_API_KEY_PATH="$work/AuthKey.p8" APPLE_API_KEY_ID=K APPLE_API_ISSUER_ID=I \
                 sh "$repo/tools/notarize_macos.sh" "$work/game.dmg" > "$work/out" 2>&1; }

if notarize Accepted; then
    grep -q 'xcrun notarytool submit .*game.dmg --wait --timeout 30m' "$calls" || fail "the DMG was not submitted with --wait and a time limit"
    [ "$(grep -c 'notarytool submit' "$calls")" = 1 ] || fail "an accepted DMG was submitted more than once"
    grep -q 'xcrun notarytool submit .*--key .*AuthKey.p8 --key-id K --issuer I' "$calls" || fail "the submission does not use the API key"
    grep -q 'xcrun stapler staple .*game.dmg' "$calls" || fail "an accepted DMG was not stapled"
    grep -q 'xcrun stapler validate' "$calls" || fail "the staple is not validated"
    grep -q 'spctl --assess --type execute .*Spirited Drive.app' "$calls" || fail "Gatekeeper is not asked about the app in the DMG"
    grep -q 'hdiutil detach' "$calls" || fail "the DMG stays mounted"
else
    fail "an accepted submission failed: $(cat "$work/out")"
fi
if notarize Invalid; then
    fail "a refused submission passed"
else
    grep -q 'xcrun notarytool log abc-123' "$calls" || fail "a refused submission does not print Apple's log"
    grep -q 'stapler staple' "$calls" && fail "a refused DMG was stapled"
    [ "$(grep -c 'notarytool submit' "$calls")" = 1 ] || fail "a refused DMG was submitted again (Apple's answer is final)"
fi
if notarize "In Progress"; then   # --timeout ran out: Apple has not answered yet
    fail "a submission still in progress passed"
else
    grep -q 'stapler staple' "$calls" && fail "a DMG still in progress was stapled"
fi
if notarize none; then
    fail "a submission with no answer passed"
else
    [ "$(grep -c 'notarytool submit' "$calls")" = 3 ] || fail "a submission with no answer (network) is not tried 3 times: $(grep -c 'notarytool submit' "$calls")"
    grep -q 'stapler staple' "$calls" && fail "a DMG with no answer was stapled"
fi
}
if command -v plutil > /dev/null 2>&1; then
    notarize_part
else
    echo "SKIPPED-PART: macos_signing: no plutil (not a Mac), the notarize part is left out; the workflow, package and keychain checks ran"
fi

# --- make_dmg.sh with a made-up hdiutil: "Resource busy" is tried again, and what hdiutil said reaches the log
mkdir "$work/dbin"
# fails the first $DMG_FAILS calls, leaving a partial image as the real one may; -quiet hides the error, as the real one does
printf '#!/bin/sh\necho "hdiutil $*" >> "%s/dcalls"\nfor a in "$@"; do out=$a; done\ncase " $* " in *" -quiet "*) q=1 ;; *) q=0 ;; esac\n[ ! -e "$out" ] || { echo "hdiutil: create failed - File exists" >&2; exit 1; }\n: > "$out"\nif [ "$(grep -c . "%s/dcalls")" -le "$DMG_FAILS" ]; then [ "$q" = 1 ] || echo "hdiutil: create failed - Resource busy" >&2; exit 1; fi\n' "$work" "$work" > "$work/dbin/hdiutil"
chmod +x "$work/dbin/hdiutil"
mkdir "$work/stage"
dmg() { rm -f "$work/dcalls" "$work/out.dmg"; env PATH="$work/dbin:$PATH" DMG_FAILS="$1" DMG_RETRY_WAIT=0 sh "$repo/tools/make_dmg.sh" "Spirited Drive 1.0" "$work/stage" "$work/out.dmg" > "$work/dout" 2>&1; }
if dmg 2; then
    [ "$(grep -c . "$work/dcalls")" = 3 ] || fail "hdiutil ran $(grep -c . "$work/dcalls") times, not 3"
    grep -q 'Resource busy' "$work/dout" || fail "the hdiutil error does not reach the log"
    grep -qF -- "create -volname Spirited Drive 1.0 -srcfolder $work/stage -format UDZO -fs HFS+ $work/out.dmg" "$work/dcalls" || fail "hdiutil's arguments changed: $(cat "$work/dcalls")"
else
    fail "a busy hdiutil that works on the third try failed the package: $(cat "$work/dout")"
fi
if dmg 9; then fail "an hdiutil that always fails passed"; else
    [ "$(grep -c . "$work/dcalls")" = 3 ] || fail "hdiutil was not tried 3 times"
fi
grep -q 'make_dmg.sh" "$APP_NAME $VERSION" "$STAGE" "$DMG"' "$pk" || fail "package_macos.sh does not make the DMG with make_dmg.sh"

[ "$fails" = 0 ] || exit 1
echo "ok"
