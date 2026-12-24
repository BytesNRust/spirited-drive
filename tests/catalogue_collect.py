#!/usr/bin/env python3
"""tools/catalogue_collect.py as the person who prepares the catalogue runs it: a workspace of made-up pieces is collected and indexed. A piece
that is not ready is named with the reason and does not stop the rest; a zip that carries this computer's paths is refused; nothing is
written inside the game's repository.

usage: catalogue_collect.py TNFS CATALOGUE_INDEX
Standard library only. Exit 0 when every case holds."""
import os
import subprocess
import sys
import tempfile
import time
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPOSITORY = os.path.dirname(HERE)
TOOL = os.path.join(REPOSITORY, "tools", "catalogue_collect.py")
failures = []


def check(ok, what, out=""):
    if not ok:
        failures.append(what)
        print("FAIL: %s\n%s" % (what, out), file=sys.stderr)


def piece(workspace, kind, ident, name=None, card="author=Ann\nlicence=CC0-1.0\n", version="1.0", files=None):
    """The piece's folder, and in its build/ the zip `name` (none: no zip)"""
    build = os.path.join(workspace, kind, ident, "build")
    os.makedirs(build, exist_ok=True)
    if name is None:
        return
    with zipfile.ZipFile(os.path.join(build, name), "w") as z:
        z.writestr("mod.ini", "id=%s\nname=Piece %s\nversion=%s\n%s" % (ident, ident, version, card))
        for path, data in (files or {"readme.txt": "hi\n"}).items():
            z.writestr(path, data)


def main(tnfs, index_tool):
    with tempfile.TemporaryDirectory() as root:
        root = os.path.realpath(root)
        workspace, out = os.path.join(root, "workspace"), os.path.join(root, "out")
        piece(workspace, "tweaks", "good", "good-1.0.zip")
        piece(workspace, "cars", "two-words", "two-words-2.0.zip", version="2.0")
        piece(workspace, "tweaks", "packed", "packed.zip")   # a tweak's zip to share has the local package's name: Studio's record says so
        os.makedirs(os.path.join(workspace, "tweaks", "packed", "studio"))
        with open(os.path.join(workspace, "tweaks", "packed", "studio", "check.ini"), "w") as f:
            f.write("problems=0\npacked=packed.zip\n")
        piece(workspace, "cars", "anon", "anon-1.0.zip", card="licence=CC0-1.0\n")
        piece(workspace, "tracks", "unlicensed", "unlicensed-1.0.zip", card="author=Ann\n")
        piece(workspace, "cars", "local-only", "local-only.zip")   # the package Install makes: never shared
        piece(workspace, "tracks", "empty")
        piece(workspace, "tweaks", "original", "original-1.0.zip", files={"SIMDATA/DRIVEDAT/AL1.TRI": "x"})
        piece(workspace, "tweaks", "leaks-home", "leaks-home-1.0.zip", files={"readme.txt": "made in %s/art\n" % os.path.expanduser("~")})
        piece(workspace, "tweaks", "leaks-ws", "leaks-ws-1.0.zip", files={"notes.ini": "from=%s\n" % workspace})
        piece(workspace, "tweaks", "leaks-win", "leaks-win-1.0.zip", files={"readme.txt": "C:\\Users\\someone\\art\n"})
        piece(workspace, "tweaks", "leaks-note", "leaks-note-1.0.zip")
        with zipfile.ZipFile(os.path.join(workspace, "tweaks", "leaks-note", "build", "leaks-note-1.0.zip"), "a") as z:
            z.comment = ("packed in %s" % os.path.expanduser("~")).encode()

        def run(*extra, folder=workspace, to=out):
            p = subprocess.run([sys.executable, "-B", TOOL, folder, "--out", to, "--tnfs", tnfs, "--index-tool", index_tool] + list(extra),
                               capture_output=True, text=True, timeout=120)
            return p.returncode, p.stdout + p.stderr

        def said(text, head):
            return [l[len(head):] for l in text.splitlines() if l.startswith(head)]

        code, text = run()
        check(code == 0, "it ended with %d" % code, text)
        check(sorted(said(text, "listed: ")) == ["good 1.0", "packed 1.0", "two-words 2.0"], "the pieces listed", text)
        left = dict(l.split(": ", 1) for l in said(text, "not ready: "))
        check(sorted(left) == ["cars/anon", "cars/local-only", "tracks/empty", "tracks/unlicensed", "tweaks/leaks-home", "tweaks/leaks-note", "tweaks/leaks-win",
                               "tweaks/leaks-ws", "tweaks/original"], "the pieces left out", text)
        check(left.get("cars/anon") == "no author" and left.get("tracks/unlicensed") == "no licence", "author and licence", text)
        check(left.get("cars/local-only") == "no zip" and left.get("tracks/empty") == "no zip", "no zip", text)
        check(left.get("tweaks/original", "") not in ("", "no zip"), "the game's own check gives its reason", text)
        for name in ("leaks-home", "leaks-note", "leaks-win", "leaks-ws"):
            check("path" in left.get("tweaks/" + name, ""), "%s: a zip with a local path" % name, text)
        check(sorted(os.listdir(os.path.join(out, "zips"))) == ["good-1.0.zip", "packed.zip", "two-words-2.0.zip"], "the zips kept", text)
        with open(os.path.join(out, "index.txt")) as f:
            first = f.read()
        check("url=https://github.com/spirited-drive-garage/spirited-drive-catalogue/releases/download/good-1.0/good-1.0.zip\n" in first,
              "the public address", first)
        check("serial=1\n" in first, "the first serial", first)

        # a newer zip: the newest is taken and the serial goes up
        piece(workspace, "tweaks", "good", "good-1.1.zip", version="1.1")
        old = os.path.join(workspace, "tweaks", "good", "build", "good-1.0.zip")
        os.utime(old, (time.time() - 100, time.time() - 100))
        code, text = run()
        check(code == 0 and "good 1.1" in said(text, "listed: ") and "good 1.0" not in said(text, "listed: "), "the newest zip", text)
        with open(os.path.join(out, "index.txt")) as f:
            check("serial=2\n" in f.read(), "the serial of the second run", text)

        # --zip: a piece with no zip gets one from Studio, run with no window
        studio = os.path.join(root, "studio")
        with open(studio, "w") as f:
            f.write("#!%s\nimport os, sys, zipfile\np = sys.argv[1]\nb = os.path.join(p, 'build')\nos.makedirs(b, exist_ok=True)\n"
                    "i = os.path.basename(p)\nif i == 'empty':\n    with zipfile.ZipFile(os.path.join(b, i + '-1.0.zip'), 'w') as z:\n"
                    "        z.writestr('mod.ini', 'id=empty\\nname=Made\\nversion=1.0\\nauthor=Ann\\nlicence=CC0-1.0\\n')\n" % sys.executable)
        os.chmod(studio, 0o755)
        code, text = run("--zip", "--studio", studio)
        check(code == 0 and "empty 1.0" in said(text, "listed: "), "a missing zip is made", text)

        # a folder "zips" that is not the tool's is not emptied
        foreign = os.path.join(root, "foreign")
        os.makedirs(os.path.join(foreign, "zips"))
        with open(os.path.join(foreign, "zips", "holiday.jpg"), "w") as f:
            f.write("mine")
        code, text = run(to=foreign)
        check(code != 0 and os.path.exists(os.path.join(foreign, "zips", "holiday.jpg")), "another's zips folder is left alone", text)
        with open(os.path.join(out, "zips", "notes.txt"), "w") as f:
            f.write("mine")
        code, text = run()
        check(code != 0 and os.path.exists(os.path.join(out, "zips", "notes.txt")), "a file added to zips is left alone", text)
        os.remove(os.path.join(out, "zips", "notes.txt"))

        # nothing is written inside the game's repository
        inside = os.path.join(REPOSITORY, "build", "catalogue-collect-must-not-exist")
        code, text = run(to=inside)
        check(code != 0 and not os.path.exists(inside), "written inside the repository", text)
        code, text = run(folder=os.path.join(root, "nothing"))
        check(code != 0 and "workspace" in text, "a folder that is no workspace", text)
    print("%d failures" % len(failures))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])))
