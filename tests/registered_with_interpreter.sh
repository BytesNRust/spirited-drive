#!/bin/sh
# Every test that runs a script is registered with its interpreter in front (COMMAND sh|bash tests/x.sh): a bare script is not a program on Windows (BAD_COMMAND, 11 CD tests
# in the Windows pilot). The interpreter is the script's own shebang. usage: registered_with_interpreter.sh REPO
set -eu
repo=${1:?usage: registered_with_interpreter.sh REPO}
bad=$(grep -n 'COMMAND \${CMAKE_SOURCE_DIR}/tests/[A-Za-z_0-9]*\.sh' "$repo/CMakeLists.txt" | cut -c1-140 || true)
[ -z "$bad" ] || { echo "registered without an interpreter:"; echo "$bad"; exit 1; }
grep -o 'COMMAND \(sh\|bash\) \${CMAKE_SOURCE_DIR}/tests/[A-Za-z_0-9]*\.sh' "$repo/CMakeLists.txt" | sort -u | while read -r _ interp path; do
    script="$repo/tests/${path##*/}"
    [ -f "$script" ] || continue
    shebang=$(head -1 "$script")
    case "$shebang:$interp" in
        '#!/bin/bash:bash' | '#!/usr/bin/env bash:bash' | '#!/bin/sh:sh') ;;
        '#!/bin/bash:sh' | '#!/usr/bin/env bash:sh') echo "${script##*/} has a bash shebang but runs with sh"; exit 1 ;;
        *) ;;
    esac
done
echo "registered_with_interpreter: ok"
