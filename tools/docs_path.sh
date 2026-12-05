# SPDX-License-Identifier: GPL-3.0-or-later
# Is a path a docs path: a *.md file or anything under docs/ or notes/ (what checks.yml's push trigger leaves out with paths-ignore). The one list the docs-only decisions share:
# tools/checks_docs_only.sh (a pull request's three required Checks jobs) and tools/gate_plan.sh (the merge queue's heavy Gate jobs). Sourced, not run: . "$(dirname "$0")/docs_path.sh"
# docs_path PATH: status 0 for a docs path, 1 for any other
docs_path() {
    case $1 in *.md | docs/* | notes/*) return 0 ;; esac
    return 1
}
