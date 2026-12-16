#!/usr/bin/env python3
"""manager_catalogue's FAILED line also reaches the Actions run page: a CI job that prints no test output still names the check."""
import os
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
