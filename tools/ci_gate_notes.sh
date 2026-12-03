#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The notes a failed test chose to make public, from a build's last ctest run: the lines that start "GATE-LOG: " (a test prints one only when it fails, for the reason it failed). The Gate's
# log is public and prints no test's output, since that can carry what a test read from the CD; so this is the one way a test says why: it prints only such a line, only its letters,
# digits, space and . , : = _ / ( ) - (nothing else survives), 300 characters at most, 40 lines at most. Nothing else of the test log is printed. A test that has no such line says nothing here.
# usage: ci_gate_notes.sh BUILD_DIR       Exit 0 always (it explains a failure; it does not decide one).
set -u
log=${1:?usage: ci_gate_notes.sh BUILD_DIR}/Testing/Temporary/LastTest.log
[ -f "$log" ] || { echo "gate notes: no test log"; exit 0; }
LC_ALL=C grep -a '^GATE-LOG: ' "$log" | LC_ALL=C sed 's/^GATE-LOG: //' | LC_ALL=C tr -cd 'A-Za-z0-9 ._:=/(),\n-' | cut -c1-300 | head -40 | sed 's/^/gate note: /'
exit 0
