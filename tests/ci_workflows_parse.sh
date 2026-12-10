#!/bin/sh
# tests/ci_workflows_parse.sh: every .github/workflows/*.yml parses as YAML (a step name with ": " broke the Nightly in #497).
# exit 77 (ctest: skipped) without PyYAML.
# usage: tests/ci_workflows_parse.sh <repo root> <python>
set -u
repo=${1:?usage: ci_workflows_parse.sh REPO PYTHON}
py=${2:?usage: ci_workflows_parse.sh REPO PYTHON}
"$py" -I - "$repo" <<'PY'
import glob, sys
try:
    import yaml
except ImportError:
    print("SKIP: PyYAML is missing, nothing checked")
    sys.exit(77)
files = sorted(glob.glob(sys.argv[1] + "/.github/workflows/*.yml"))
bad = 0
for f in files:
    try:
        with open(f) as h:
            doc = yaml.safe_load(h)
        if not isinstance(doc, dict) or "jobs" not in doc:
            raise ValueError("no jobs section")
    except Exception as e:
        print("FAIL: %s: %s" % (f, str(e).replace("\n", " ")), file=sys.stderr)
        bad += 1
if not files:
    print("FAIL: no workflows found", file=sys.stderr)
    bad += 1
if not bad:
    print("ok: ci_workflows_parse (%d files)" % len(files))
sys.exit(1 if bad else 0)
PY
