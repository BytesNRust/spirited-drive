#!/usr/bin/env python3
"""manager_catalogue's FAILED line also reaches the Actions run page: a CI job that prints no test output still names the check."""
import contextlib
import io
import os
import sys
import tempfile

import manager_catalogue

with tempfile.TemporaryDirectory() as tmp:
    summary = os.path.join(tmp, "summary.md")
    open(summary, "w").write("earlier step\n")
    os.environ["GITHUB_STEP_SUMMARY"] = summary
    manager_catalogue.report(["first check", "second check"], ["/index"])
    text = open(summary).read()
    assert text == "earlier step\nmanager_catalogue FAILED: first check; second check | server saw: ['/index']\n", repr(text)
    del os.environ["GITHUB_STEP_SUMMARY"]
    manager_catalogue.report(["third check"], [])   # outside Actions: stderr only
    assert open(summary).read() == text

# a failed check, and a test that dies, name themselves in a GATE-LOG line: the Gate's log prints those and no other output (tools/ci_gate_notes.sh),
# and they are there when the run is cancelled and the run page has no summary
err = io.StringIO()
with contextlib.redirect_stderr(err):
    manager_catalogue.check(False, "a slow index: the reason: ['why: what it said']", "what the program said")
    try:
        raise ValueError("what a file held")
    except ValueError:
        sys.excepthook(*sys.exc_info())
said = [l for l in err.getvalue().splitlines() if l.startswith("GATE-LOG: ")]
assert said == ["GATE-LOG: catalogue: a slow index: the reason", "GATE-LOG: catalogue: ValueError at manager_catalogue_summary.py line %d" % (28,)], said
manager_catalogue.failures.clear()
