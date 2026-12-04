#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The cd-data action's script (.github/actions/cd-data/fetch.sh) and tools/pack_workspace.sh: without the key or the token it fails and says which; with a gh of our own that "downloads" a made-up archive,
# it unpacks the right one and refuses a wrong key or a wrong hash. The decrypting part needs age and zstd (not in CI's build jobs): left out, and said so, without them. No CD data.
# usage: cd_data_fetch.sh REPO
set -eu
fetch=${1:?repo}/.github/actions/cd-data/fetch.sh
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); }
# the CI's names (tests/ci/workflows.txt, tools/ci_name.sh): a rename is made there, not in this script
name() { sh "${1:?repo}/tools/ci_name.sh" "$2"; }
wf_gate=$(name "$1" gate_workflow) && wf_macos_main=$(name "$1" macos_main_workflow) && gate_job=$(name "$1" gate_job) || { echo "FAIL: tests/ci/workflows.txt lacks a name"; exit 1; }
export CD_REPO=o/r CD_TAG=t
zeros=0000000000000000000000000000000000000000000000000000000000000000
echo "cd.tar.zst.age $zeros" > "$work/blob"

refuses() {   # WORDS DEST ENV...: fetch.sh fails, says WORDS and makes no DEST
  words=$1 dest=$2; shift 2
  if out=$(env "$@" sh "$fetch" "$dest" "${BLOB:-$work/blob}" 2>&1); then fail "it did not fail ($words): $out"; fi
  case $out in *"$words"*) ;; *) fail "the failure does not say '$words': $out";; esac
  [ ! -e "$dest/original" ] || fail "$dest/original was made though it failed ($words)"
}
refuses "CD_AGE_KEY is empty" "$work/d1" CD_AGE_KEY= CD_REPO_TOKEN=x
refuses "CD_REPO_TOKEN is empty" "$work/d2" CD_AGE_KEY=x CD_REPO_TOKEN=
printf '# nothing yet\n' > "$work/empty"
echo "cd.tar.zst.age 123" > "$work/short"
printf 'cd.tar.zst.age %s\nother %s\n' $zeros $zeros > "$work/two"
echo "../x $zeros" > "$work/path"
for b in empty short two; do BLOB="$work/$b"; refuses "names no data yet" "$work/d3$b" CD_AGE_KEY=x CD_REPO_TOKEN=x; done
BLOB="$work/path"; refuses "is not an asset name" "$work/d3p" CD_AGE_KEY=x CD_REPO_TOKEN=x
BLOB=
# the repository's own blob.txt is empty or well formed
own=$(dirname "$fetch")/blob.txt
for f in "$own" "$(dirname "$fetch")/blob-workspace.txt"; do
  [ -f "$f" ] || fail "no $f"
  [ -z "$(sed -e 's/#.*//' -e '/^[[:space:]]*$/d' "$f")" ] || sed -e 's/#.*//' -e '/^[[:space:]]*$/d' "$f" | grep -qxE '[A-Za-z0-9._-]+ [0-9a-f]{64}' || fail "$f is not 'asset sha256'"
done
# the public key new uploads are encrypted for is written down: one line, nothing of a private key
pub=$(dirname "$fetch")/recipient.txt
[ "$(grep -v '^#' "$pub" 2>/dev/null | grep -cxE 'age1[0-9a-z]{58}')" = 1 ] && [ "$(grep -vc '^#' "$pub")" = 1 ] || fail "$pub is not one age public key"
! grep -qi 'AGE-SECRET-KEY' "$pub" || fail "$pub holds a private key"
# the action unpacks the workspace inside the folder the jobs delete, and only the two jobs that run its tests ask for it
action=$(dirname "$fetch")/action.yml
grep -qF '"$temp/cd/ws" "$action/blob-workspace.txt" workspace/tracks/AL1' "$action" || fail "action.yml does not unpack the workspace under RUNNER_TEMP/cd"
asked=$(awk '/^  [a-z][a-z0-9-]*:[[:space:]]*$/ { job = $1 } /^          workspace: / { printf "%s%s ", job, $2 }' "${1}/.github/workflows/${wf_gate}")
[ "$asked" = "test:'true' test-macos:'true' " ] || fail "the jobs that ask for the workspace: $asked"
mkdir "$work/there"
refuses "exists already" "$work/there" CD_AGE_KEY=x CD_REPO_TOKEN=x

# the public log of the CD jobs: the workflow never prints a test's output and uploads nothing
flow=${1}/.github/workflows/${wf_gate}
code() { sed -e 's/^#.*//' -e 's/[[:space:]]#.*//' "$1"; }   # without its comments; a # inside a word (nixpkgs#imagemagick) is not one, and hides nothing after it
bad=$(code "$flow" | grep -nE -e '--output-on-failure|--test-output-size|--verbose|--extra-verbose| -VV? |CTEST_OUTPUT_ON_FAILURE|upload-artifact|LastTest' || true)
[ -z "$bad" ] || fail "${wf_gate} would put test output or files in public: $bad"
[ "$(code "$flow" | grep -c 'ctest --test-dir build -I ')" = 2 ] || fail "${wf_gate}'s two test steps (Linux, macOS) are not where this check looks"
# the picture checks run only through tools/gate_pictures.sh, which prints verdicts: the tools it runs would put the game's logs in public
direct=$(code "$flow" | grep -nE 'golden_frames|frame_compare|menu_compare|menu_walk' || true)
[ -z "$direct" ] || fail "${wf_gate} runs a picture tool itself: $direct"
code "$flow" | grep -q 'sh tools/gate_pictures.sh ' || fail "${wf_gate}'s picture checks are not where this check looks"

# main's ruleset asks for a check named "gate": any workflow's job of that name would satisfy it, so only gate.yml has one, and it passes only with the macOS jobs
for f in "$(dirname "$flow")"/*.yml; do
    n=$(code "$f" | grep -cE "^  ${gate_job}:[[:space:]]*\$|^    name:[[:space:]]*[\"']?${gate_job}[\"']?[[:space:]]*\$" || true)
    if [ "$f" = "$flow" ]; then [ "$n" -eq 2 ] || fail "${wf_gate}'s job gate is not where this check looks"
    else [ "$n" -eq 0 ] || fail "$(basename "$f") has a job named gate: it would satisfy main's required check"
    fi
done
code "$flow" | grep -qxF '    branches: [gate-candidate]' || fail "${wf_gate} does not run on a push to gate-candidate: main's required check counts only such a run"
code "$flow" | grep -qxF "          MACOS: \${{ github.event_name == 'push' || inputs.macos }}" || fail "${wf_gate}'s macOS jobs do not run on a push to gate-candidate (the merge queue's group is Linux only: ${wf_macos_main})"
code "$flow" | grep -qxF "    if: needs.plan.outputs.run == 'true' && needs.plan.outputs.macos == 'true'" || fail "${wf_gate}'s macOS jobs do not take the plan's word"
code "$flow" | grep -qF 'test "${{ needs.test-macos.result }}" = "$want"' && code "$flow" | grep -qF 'want=success' || fail "${wf_gate}'s job gate passes without the macOS jobs (outside the merge queue)"

# every job that holds the key takes the data before any other action, and deletes it whatever happened
awkout=$(code "$flow" | awk '
    /^  [a-z][a-z0-9-]*:[[:space:]]*$/ { job = $1; seen = 0 }
    /^      - / || /^        uses:/ { if (match($0, /uses: *[^ ]+/)) { u = substr($0, RSTART + 5, RLENGTH - 5); gsub(/^ +/, "", u); if (u !~ /^actions\/checkout@/ && !seen) { if (u == "./.github/actions/cd-data") { seen = 1; held[job] = 1 } else first[job] = u } } }
    /rm -rf "\$\{RUNNER_TEMP:\?\}\/cd"/ { del[job] = 1 }
    END { for (j in held) { n++; if (j in first) print j " runs " first[j] " before cd-data"; if (!(j in del)) print j " does not delete the data" } if (n != 4) print "jobs that take the data: " n+0 }')
[ -z "$awkout" ] || fail "${wf_gate}'s jobs with the data: $awkout"

# the one cache a gate run saves: the sanitizers' compiler objects, from main only (a branch's objects must never feed main's gate), after the build and before the tests
saves=$(code "$flow" | awk '
    function check() { if (step ~ /uses: *actions\/cache(\/save)?@/) { n++
            if (step !~ /if: github\.ref == .refs\/heads\/main. && matrix\.build == .asan. && matrix\.shard == 1[[:space:]]*\n/) print "a save without the main-only condition"
            if (step !~ /key: ccache-ubuntu-24\.04-sanitizers-/) print "a save that is not the sanitizers ccache"
            if (tested) print "a save after the tests" }
        step = "" }
    /^  [a-z][a-z0-9-]*:[[:space:]]*$/ { check(); tested = 0 }
    /^      - / { check() }
    /ctest --test-dir build -I / { tested = 1 }
    { step = step $0 "\n" }
    END { check(); if (n != 1) print "cache saves: " n+0 }')
[ -z "$saves" ] || fail "${wf_gate}'s cache saves: $saves"

# age on a macOS runner (install_age.sh): a release archive of a pinned sha256. Here a made-up archive read from a file:// address
install=$(dirname "$fetch")/install_age.sh
mkdir -p "$work/rel/age"
printf '#!/bin/sh\necho made-up age\n' > "$work/rel/age/age"
chmod +x "$work/rel/age/age"
tar -C "$work/rel" -czf "$work/age.tar.gz" age
asum=$(python3 -I -c 'import hashlib, sys; print(hashlib.sha256(open(sys.argv[1], "rb").read()).hexdigest())' "$work/age.tar.gz")
out=$(sh "$install" "$work/agebin" "file://$work/age.tar.gz" "$asum" 2>&1) || fail "install_age, the good case: $out"
[ "$("$work/agebin/age" 2>/dev/null)" = "made-up age" ] || fail "install_age did not leave age in its folder: $out"
if out=$(sh "$install" "$work/agebad" "file://$work/age.tar.gz" $zeros 2>&1); then fail "install_age took an archive of another sha256: $out"; fi
case $out in *"not the pinned"*) ;; *) fail "install_age's failure does not say 'not the pinned': $out";; esac
[ ! -e "$work/agebad/age" ] || fail "install_age installed it though the sha256 was wrong"
if sh "$install" "$work/agenone" "file://$work/no-such.tar.gz" "$asum" >/dev/null 2>&1; then fail "install_age did not fail with no archive"; fi
# its own address is a release's, with a version, and its two hashes are written in full (never "latest", never read from the download)
grep -q 'github.com/FiloSottile/age/releases/download/v[0-9][0-9.]*$' "$install" || fail "install_age.sh's address is not a versioned release"
[ "$(grep -cE 'sha=[0-9a-f]{64}' "$install")" = 3 ] || fail "install_age.sh does not pin a sha256 for each of the two Mac processors and the Windows one"
# a Windows runner: a zip with age/age.exe (read by Python: Git Bash has no unzip); the action installs it only there, checks zstd, and links original/ by moving it (no symlinks)
python3 -I -c 'import sys, zipfile
with zipfile.ZipFile(sys.argv[1], "w") as z:
    z.writestr("age/age.exe", "made-up age.exe")' "$work/age.zip"
zsum=$(python3 -I -c 'import hashlib, sys; print(hashlib.sha256(open(sys.argv[1], "rb").read()).hexdigest())' "$work/age.zip")
out=$(sh "$install" "$work/agewin" "file://$work/age.zip" "$zsum" 2>&1) || fail "install_age, a Windows zip: $out"
[ "$(cat "$work/agewin/age.exe")" = "made-up age.exe" ] || fail "install_age did not leave age.exe from the zip: $out"
if out=$(sh "$install" "$work/agewinbad" "file://$work/age.zip" $zeros 2>&1); then fail "install_age took a zip of another sha256: $out"; fi
[ ! -e "$work/agewinbad/age.exe" ] || fail "install_age left age.exe though the sha256 was wrong"
grep -q "age-v[0-9.]*-windows-amd64.zip" "$install" || fail "install_age.sh has no Windows release"
grep -q "runner.os == 'Windows'" "$action" && grep -q 'mv "$temp/cd/original" "$work/original"' "$action" || fail "action.yml does not install age and move original/ on Windows"

if command -v age >/dev/null && command -v age-keygen >/dev/null && command -v zstd >/dev/null; then
  mkdir -p "$work/src/original/SIMDATA" "$work/bin"
  echo made-up > "$work/src/original/SIMDATA/A"
  tar -C "$work/src" -cf - original | zstd -q > "$work/plain.tar.zst"
  key=$(age-keygen 2>/dev/null)
  other=$(age-keygen 2>/dev/null)
  age -r "$(printf '%s\n' "$key" | age-keygen -y)" -o "$work/cd.tar.zst.age" "$work/plain.tar.zst"
  sha=$(python3 -I -c 'import hashlib, sys; print(hashlib.sha256(open(sys.argv[1], "rb").read()).hexdigest())' "$work/plain.tar.zst")
  cat > "$work/bin/gh" <<'SH'
#!/bin/sh
# gh release download TAG -R REPO -p ASSET -D DIR
[ "$GH_TOKEN" = good ] || exit 1
cp "$FAKE_ASSET" "${9}/$7"
SH
  chmod +x "$work/bin/gh"
  PATH="$work/bin:$PATH"
  export FAKE_ASSET="$work/cd.tar.zst.age"
  echo "cd.tar.zst.age $sha" > "$work/blob"
  out=$(CD_AGE_KEY="$key" CD_REPO_TOKEN=good sh "$fetch" "$work/ok" "$work/blob" 2>&1) || fail "the good case: $out"
  cmp -s "$work/ok/original/SIMDATA/A" "$work/src/original/SIMDATA/A" || fail "the unpacked file differs"
  case $out in *"$key"*) fail "the key was printed";; esac
  [ "$out" = "cd-data: unpacked" ] || fail "the good case prints more than its one line: $out"
  refuses "could not download" "$work/d4" CD_AGE_KEY="$key" CD_REPO_TOKEN=bad
  refuses "could not decrypt" "$work/d5" CD_AGE_KEY="$other" CD_REPO_TOKEN=good
  echo "cd.tar.zst.age $zeros" > "$work/blob"
  refuses "is not the expected data" "$work/d6" CD_AGE_KEY="$key" CD_REPO_TOKEN=good

  # the workspace copy (tools/pack_workspace.sh, then fetch.sh): the three folders and no other, no .DS_Store, no owner's name in the archive, the files' times kept
  b=$work/backup
  mkdir -p "$b/cars/ansx" "$b/cars/ldiabl" "$b/cars/other" "$b/tracks/AL1" "$b/tracks/other"
  for f in cars/ansx/a cars/ldiabl/b cars/other/c tracks/AL1/d tracks/other/e cars/ansx/.DS_Store; do echo made-up > "$b/$f"; done
  touch -t 202001020304 "$b/cars/ansx/a"
  said=$(sh "${1}/tools/pack_workspace.sh" "$b" "$(printf '%s\n' "$key" | age-keygen -y)" "$work/packed" 2>&1) || fail "pack_workspace: $said"
  line=$(printf '%s\n' "$said" | tail -1)
  asset=${line% *}
  [ -f "$work/packed/$asset" ] || fail "pack_workspace made no $asset: $said"
  echo "$line" > "$work/blob-ws"
  export FAKE_ASSET="$work/packed/$asset"
  out=$(CD_AGE_KEY="$key" CD_REPO_TOKEN=good sh "$fetch" "$work/ws" "$work/blob-ws" workspace/tracks/AL1 2>&1) || fail "the workspace: $out"
  got=$(cd "$work/ws" && find . -type f | LC_ALL=C sort | tr '\n' ' ')
  [ "$got" = "./workspace/cars/ansx/a ./workspace/cars/ldiabl/b ./workspace/tracks/AL1/d " ] || fail "the workspace holds: $got"
  [ -n "$(find "$work/ws/workspace/cars/ansx/a" ! -newer "$b/cars/ansx/a")" ] || fail "the workspace's file times were not kept"
  owners=$(printf '%s\n' "$key" | age -d -i - "$work/packed/$asset" | zstd -dc | python3 -I -c 'import sys, tarfile
print(sorted({(m.uid, m.gid, m.uname, m.gname) for m in tarfile.open(fileobj=sys.stdin.buffer, mode="r|")}))')
  [ "$owners" = "[(0, 0, '', '')]" ] || fail "the archive names owners: $owners"
  echo "cd.tar.zst.age $sha" > "$work/blob"   # the CD's stand-in, rightly named: it holds no workspace
  if out=$(FAKE_ASSET="$work/cd.tar.zst.age" CD_AGE_KEY="$key" CD_REPO_TOKEN=good sh "$fetch" "$work/d7" "$work/blob" workspace/tracks/AL1 2>&1); then fail "an archive without the workspace was taken: $out"; fi
  case $out in *"holds no workspace/tracks/AL1"*) ;; *) fail "the failure does not say what the archive lacks: $out";; esac
else
  echo "note: no age/zstd here: the download and decrypt cases were not run"
fi
[ "$failures" = 0 ] || exit 1
echo "cd_data_fetch: ok"
