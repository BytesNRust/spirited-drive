# SPDX-License-Identifier: GPL-3.0-or-later
# Sourced by a test that runs the game or an editor: why a run of it failed, in the "GATE-LOG:" lines tools/ci_gate_notes.sh prints in the public CI log. From the run's logs
# only what the input script, the marks and a sanitizer say and the last line, and every path cut to its file's name.
#   gate_start                              before each run: the time it starts
#   gate_note TEST WHAT STATUS LOG...       WHAT up to its first colon (what follows may be a program's output)
gate_start() { gate_t0=$(date +%s); }
gate_note() {
    gate_test=$1 gate_status=$3
    gate_what=$(printf '%s' "${2%%:*}" | LC_ALL=C sed 's#[^ "(=]*[/\\]##g')
    shift 3
    case $gate_status in 124|137) gate_status="$gate_status (timed out)" ;; esac
    printf 'GATE-LOG: %s: %s, status %s after %s s\n' "$gate_test" "$gate_what" "$gate_status" "$(($(date +%s) - ${gate_t0:-$(date +%s)}))"
    for gate_log in "$@"; do
        [ -s "$gate_log" ] || { echo "GATE-LOG: $gate_test: no log"; continue; }
        # a path loses its folders: what is left of it names a file, not a machine or a player
        LC_ALL=C tr -d '\r' < "$gate_log" | LC_ALL=C sed 's#[^ "(=]*[/\\]##g' | LC_ALL=C awk -v test="$gate_test" '
            /^input script: step [0-9]+: waiting for / { w = $0; sub(/^.* waiting for /, "", w) }
            /^input script: step [0-9]+: .* came$/ { w = "" }
            /^input script: .* timed out/ { out = $0; sub(/^input script: /, "", out) }
            /^mark:/ { mark = substr($0, 6) }
            /^--steps/ { step = $0; sub(/^--steps:? */, "", step) }
            /^SUMMARY: [A-Za-z]*Sanitizer/ { s = substr($0, 10) }
            /runtime error: / { s = $0 }
            NF { last = $0 }
            function say(what, v) { if (v != "") printf "GATE-LOG: %s: %s %s\n", test, what, substr(v, 1, 160) }
            END { say("waiting for", w); say("gave up", out); say("last mark", mark); say("step said", step); say("sanitizer", s); say("last line", last) }'
    done
}
