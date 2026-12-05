#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# docs/modding.md says what Studio does now: geometry can be replaced, and the model import has its section. Script only (no build): part of the docs label, which the merge queue runs
# alone for a group that changes only docs.
# usage: docs_modding.sh REPO
set -u
repo=${1:?usage: docs_modding.sh REPO}
doc=$repo/docs/modding.md
fails=0
fail() { echo "FAIL: $*" >&2; fails=$((fails + 1)); }
grep -q "Geometry cannot be replaced yet" "$doc" && fail "docs/modding.md still says geometry cannot be replaced"
grep -q "^#### Importing a model" "$doc" || fail "docs/modding.md has no Importing a model section"
[ "$fails" -eq 0 ] && echo "docs_modding: ok"
exit "$fails"
