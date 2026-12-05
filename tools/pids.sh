# pids.sh: stop only the processes a script started, by their process ids and never by a name or a command line.
# Source it from a POSIX sh script (". tools/pids.sh"); it defines functions only. One place reads the process table (pids_table),
# so a platform whose ps differs (Windows with MSYS2) changes that one function.
#
#   pids_note FILE PID...        remember started processes (one id a line in FILE)
#   pids_children PID            the direct children of PID, one id a line (what "pkill -P PID" matched)
#   pids_descendants PID         children, their children and so on
#   pids_signal SIG PID...       send SIG to each PID that is still there (never an error)
#   pids_signal_children SIG PID...   send SIG to the children of each PID
#   pids_stop FILE [SIG]         SIG (default TERM) to every noted process and to what it started
#   pids_show PID...             "pid command" of each PID still there, for a failure report

# Windows (MSYS2): ps takes neither -A nor -o, and the game is a native program that MSYS's kill cannot signal without its Windows id: the table comes from "ps -W"
# (columns PID PPID PGID WINPID ...), and a signal reaches a native process through taskkill (a close message first) or "kill -f" (by its Windows id)
pids_windows() { case $(uname -s 2> /dev/null) in MINGW* | MSYS* | CYGWIN*) return 0 ;; esac; return 1; }

# the process table, "pid ppid" a line (the one ps call; -A -o pid= -o ppid= is the same on macOS and Linux)
pids_table() {
    if pids_windows; then pids_table_windows "$(ps -W 2> /dev/null)"; else ps -A -o pid= -o ppid= 2> /dev/null; fi
}

# "pid ppid" a line from the text of "ps -W" (a header line first, then PID PPID PGID WINPID TTY UID STIME COMMAND): kept apart so a test can feed it a canned text
pids_table_windows() { printf '%s\n' "$1" | awk 'NR > 1 && $1 ~ /^[0-9]+$/ && $2 ~ /^[0-9]+$/ { print $1, $2 }'; }

# the Windows id of a process (the fourth column of "ps -W")
pids_winpid() { ps -W 2> /dev/null | awk -v p="$1" 'NR > 1 && $1 == p { print $4 }'; }

# one signal to one process on Windows. A program started from MSYS (the game under "timeout") is native: MSYS's kill reports success for it without ending it, and ending the wrapper leaves
# the program running, so every signal goes by the Windows id to taskkill, with /T for the processes under it. KILL is /F at once; anything else first asks (the close message to the
# program's window, which a game with no window ignores), then ends it: a native program has no other signal
pids_signal_windows() {
    local sig=$1 p=$2 w
    w=$(pids_winpid "$p")
    if [ -n "$w" ]; then
        if [ "$sig" != KILL ] && taskkill //T //PID "$w" > /dev/null 2>&1; then return 0; fi
        if taskkill //F //T //PID "$w" > /dev/null 2>&1; then return 0; fi
    fi
    kill -f -KILL "$p" 2> /dev/null || kill -KILL "$p" 2> /dev/null || true
}

pids_note() {
    local file=$1
    shift
    local p
    for p in "$@"; do printf '%s\n' "$p" >> "$file"; done
}

pids_children() { pids_table | awk -v p="$1" '$2 == p { print $1 }'; }

pids_descendants() {
    pids_table | awk -v root="$1" '
        { kids[$2] = kids[$2] " " $1 }
        function walk(p,   n, i, list) {
            n = split(kids[p], list, " ")
            for (i = 1; i <= n; i++) { print list[i]; walk(list[i]) }
        }
        END { walk(root) }'
}

pids_signal() {
    local sig=$1
    shift
    local p
    for p in "$@"; do
        case $p in '' | *[!0-9]*) continue ;; esac   # an empty or non-numeric id (a pid file not written yet) is never a target: kill 0 would signal the whole group
        [ "$p" -gt 1 ] || continue
        if pids_windows; then pids_signal_windows "$sig" "$p"; else kill -"$sig" "$p" 2> /dev/null || true; fi
    done
}

pids_signal_children() {
    local sig=$1
    shift
    local p
    for p in "$@"; do
        # shellcheck disable=SC2046
        pids_signal "$sig" $(pids_children "$p")
    done
}

pids_stop() {
    local file=$1 sig=${2:-TERM}
    [ -f "$file" ] || return 0
    local p kids
    while read -r p; do
        kids=$(pids_descendants "$p")
        # shellcheck disable=SC2086
        pids_signal "$sig" $kids "$p"
    done < "$file"
}

pids_show() {
    local p
    for p in "$@"; do
        case $p in '' | *[!0-9]*) continue ;; esac
        ps -p "$p" -o pid= -o command= 2> /dev/null || true
    done
}
