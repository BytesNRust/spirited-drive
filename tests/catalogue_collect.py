#!/usr/bin/env python3
"""tools/catalogue_collect.py as the person who prepares the catalogue runs it: a workspace of made-up pieces is collected and indexed. A piece
that is not ready is named with the reason and does not stop the rest; a zip that carries this computer's paths is refused; nothing is
written inside the game's repository.

usage: catalogue_collect.py TNFS CATALOGUE_INDEX
Standard library only. Exit 0 when every case holds."""
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zipfile
import zlib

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


def picture(width=64, height=40):
    """A grey PNG, whole: the game's check reads every chunk"""
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
    rows = zlib.compress((b"\0" + b"\x80" * 3 * width) * height)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">II5B", width, height, 8, 2, 0, 0, 0)) + chunk(b"IDAT", rows) + chunk(b"IEND", b"")


def pictures(root, run):
    """A piece's picture goes beside the zips, is listed, and is uploaded to the piece's release"""
    workspace, ready = os.path.join(root, "shown"), os.path.join(root, "shown-out")
    thumbs, sheet = os.path.join(ready, "thumbs"), os.path.join(ready, "publish.txt")
    piece(workspace, "tweaks", "seen", "seen-1.0.zip", files={"preview.png": picture()})
    piece(workspace, "tweaks", "unseen", "unseen-1.0.zip")

    def go(*extra):
        return run(*extra, folder=workspace, to=ready)

    def read(name):
        with open(os.path.join(ready, name)) as f:
            return f.read()

    code, text = go()
    check(code == 0 and os.listdir(thumbs) == ["seen-1.0.png"], "a plain run keeps the pictures", text)
    check(read("index.txt").count("thumb_url=") == 1 and "/seen-1.0/seen-1.0.png\n" in read("index.txt"), "and lists them", read("index.txt"))
    with open(os.path.join(thumbs, "mine.png"), "w") as f:
        f.write("mine")
    code, text = go()
    check(code != 0 and os.path.exists(os.path.join(thumbs, "mine.png")), "a file added to thumbs is left alone", text)

    ready = os.path.join(root, "shown-publish")
    thumbs = os.path.join(ready, "thumbs")
    code, text = go("--for-publishing", "seen")
    check(code == 0 and os.listdir(thumbs) == ["seen-1.0.png"], "publishing keeps the picture", text)
    check("gh release upload seen-1.0 thumbs/seen-1.0.png --clobber" in read("publish.txt"), "and uploads it", read("publish.txt"))
    code, text = go("--for-publishing", "unseen")
    check(code == 0 and os.listdir(thumbs) == ["seen-1.0.png"] and "thumb_url=" in read("index.txt"), "it stays when another is added", text)
    code, text = go("--withdraw", "seen", "a test")
    check(code == 0 and os.listdir(thumbs) == [] and "thumb_url=" not in read("index.txt") and "thumbs/" not in read("publish.txt"),
          "and leaves with its piece", text)


def openssl():
    """An openssl that signs with Ed25519 (macOS's own does not); "" with none"""
    for name in (os.environ.get("OPENSSL"), "openssl", "/usr/local/bin/openssl", "/opt/homebrew/bin/openssl"):
        if not name:
            continue
        with tempfile.TemporaryDirectory() as temp:   # it signs, as the script does: 1.1.1 makes the key and has no -rawin
            key = os.path.join(temp, "key.pem")
            try:
                p = subprocess.run([name, "genpkey", "-algorithm", "ed25519", "-out", key], capture_output=True)
                if p.returncode == 0:
                    p = subprocess.run([name, "pkeyutl", "-sign", "-rawin", "-inkey", key, "-in", key], capture_output=True)
            except OSError:
                continue
        if p.returncode == 0:
            return name
    return ""


def publishing(root, workspace, run):
    """--for-publishing: what was published stays in the index, a changed piece needs a new version, a withdrawn one leaves; then the
    signing step, with a key made here"""
    ready = os.path.join(root, "publish")

    def go(*extra):
        return run(*extra, to=ready)

    def index():
        with open(os.path.join(ready, "index.txt")) as f:
            return f.read()

    def held():
        return sorted(os.listdir(os.path.join(ready, "published")))

    piece(workspace, "tweaks", "first", "first-1.0.zip")
    piece(workspace, "tweaks", "second", "second.zip")
    os.makedirs(os.path.join(workspace, "tweaks", "second", "studio"))
    with open(os.path.join(workspace, "tweaks", "second", "studio", "check.ini"), "w") as f:
        f.write("packed=second.zip\n")
    code, text = go("--for-publishing", "first")
    check(code == 0 and held() == ["first-1.0.zip"], "only the piece asked for is published", text)
    check("id=first\n" in index() and "id=good\n" not in index() and "serial=1\n" in index(), "its index", index())
    code, text = go("--for-publishing", "second")
    check(code == 0 and held() == ["first-1.0.zip", "second-1.0.zip"], "the release's name, and the first one kept", text)
    check("id=first\n" in index() and "id=second\n" in index() and "serial=2\n" in index(), "publishing twice keeps the first piece", index())
    with open(os.path.join(ready, "publish.txt")) as f:
        sheet = f.read()
    emergency = os.path.join(ready, "emergency", "index.txt")
    text_of = open(emergency).read() if os.path.exists(emergency) else ""
    check("serial=3\n" in text_of and "[entry]" not in text_of, "the empty index for an emergency, one serial ahead", text_of)
    for wanted in ("catalogue_sign.sh", "first-1.0", "second-1.0", "index.sig", "spirited-drive-garage/spirited-drive-catalogue"):
        check(wanted in sheet, "the sheet of steps: %s" % wanted, sheet)

    before = index()
    piece(workspace, "tweaks", "first", "first-1.0.zip", files={"readme.txt": "changed\n"})
    code, text = go("--for-publishing", "first")
    check(code != 0 and "version" in text and index() == before, "other content under the same version", text)
    code, text = go("--for-publishing", "anon")
    check(code != 0 and "anon" in text and index() == before, "a piece that is not ready is not published", text)
    code, text = go()
    check(code != 0 and index() == before, "a plain run does not overwrite what is published", text)

    with open(os.path.join(ready, "index.sig"), "w") as f:
        f.write("old")
    with open(os.path.join(ready, "emergency", "index.sig"), "w") as f:
        f.write("old")
    code, text = go("--withdraw", "first", "asked by its author")
    check(code == 0 and held() == ["second-1.0.zip"], "the withdrawn piece leaves", text)
    check("id=first\nsha256=" in index().split("[withdrawn]\n")[-1] and "reason=asked by its author\n" in index() and "serial=3\n" in index(),
          "it is named as withdrawn", index())
    check(not os.path.exists(os.path.join(ready, "index.sig")), "the old signature does not stay beside a new index", text)
    with open(emergency) as f:
        text_of = f.read()
    check(not os.path.exists(os.path.join(ready, "emergency", "index.sig")) and "serial=4\n" in text_of and "id=first\n" in text_of and "[entry]" not in text_of,
          "the emergency index is made again: the withdrawals, no piece, no old signature", text_of)
    code, text = go("--for-publishing", "first")
    check(code != 0 and "version" in text, "a release already made is not made again with other content", text)
    os.remove(os.path.join(workspace, "tweaks", "first", "build", "first-1.0.zip"))
    piece(workspace, "tweaks", "first", "first-1.1.zip", version="1.1")
    code, text = go("--for-publishing", "first")
    check(code == 0 and "[withdrawn]" in index() and "version=1.1\n" in index() and "serial=4\n" in index(), "a new version after a withdrawal", text)

    # the emergency index cannot be made (a file in its folder's place): the folder stays as it was
    spare, before, kept = os.path.join(ready, "emergency"), index(), held()
    os.rename(spare, spare + ".aside")
    with open(spare, "w") as f:
        f.write("in the way")
    code, text = go("--withdraw", "second", "a test")
    check(code != 0 and index() == before and held() == kept, "a failed emergency index leaves the index and the published zips", text + index())
    os.remove(spare)
    os.rename(spare + ".aside", spare)

    # a run cut before it wrote releases.txt: the zip still published says what the release holds
    os.remove(os.path.join(ready, "releases.txt"))
    before = index()
    piece(workspace, "tweaks", "second", "second.zip", files={"readme.txt": "other\n"})
    code, text = go("--for-publishing", "second")
    check(code != 0 and "version" in text and index() == before, "other content than the published zip's, with no record", text)

    # a version with a dash: updated and withdrawn like any other
    piece(workspace, "tweaks", "dashed", "dashed-1.0-beta.zip", version="1.0-beta")
    code, text = go("--for-publishing", "dashed")
    check(code == 0 and "dashed-1.0-beta.zip" in held(), "a version with a dash", text)
    newer = os.path.join(workspace, "tweaks", "dashed", "build", "dashed-1.0-beta.zip")
    os.remove(newer)
    piece(workspace, "tweaks", "dashed", "dashed-1.1-beta.zip", version="1.1-beta")
    code, text = go("--for-publishing", "dashed")
    check(code == 0 and "dashed-1.1-beta.zip" in held() and "dashed-1.0-beta.zip" not in held(), "its update takes the old one's place", text)
    code, text = go("--withdraw", "dashed", "a test")
    check(code == 0 and not [n for n in held() if n.startswith("dashed")], "and it can be withdrawn", text)

    # the card as the game reads it, spaces round the "="; and what Finder leaves in a folder that was opened
    spaced = os.path.join(workspace, "tweaks", "spaced", "build")
    os.makedirs(spaced)
    with zipfile.ZipFile(os.path.join(spaced, "spaced-1.0.zip"), "w") as z:
        z.writestr("mod.ini", "id = spaced\nname = Spaced\nversion = 1.0\nauthor = Ann\nlicence = CC0-1.0\n")
    with open(os.path.join(ready, "published", ".DS_Store"), "w") as f:
        f.write("finder")
    code, text = go("--for-publishing", "spaced")
    check(code == 0 and "spaced-1.0.zip" in held() and ".DS_Store" not in held(), "a card with spaces, and a .DS_Store in published", text)
    with open(os.path.join(ready, "published", ".DS_Store"), "w") as f:
        f.write("finder")
    code, text = go("--withdraw", "spaced", "a test")
    with open(os.path.join(ready, "publish.txt")) as f:
        sheet = f.read()
    check(code == 0 and "spaced-1.0.zip" not in held(), "it can be withdrawn", text)
    check(".DS_S" not in sheet, "no release is asked for what is not a piece", sheet)

    exports = os.path.join(root, "exports")   # what the Manager's "Make a mod..." writes
    os.makedirs(exports)
    with zipfile.ZipFile(os.path.join(exports, "night-1.0.zip"), "w") as z:
        z.writestr("mod.ini", "id=night\nname=Night\nversion=1.0\ntype=edition\nauthor=Ann\nlicence=CC0-1.0\nneeds=first\n")
        z.writestr("edition.ini", "name=Night\ncars=rx7\ntracks=city\ntweaks=first\n")
    code, text = go("--for-publishing", "night")
    check(code != 0 and "night-1.0.zip" not in held(), "an edition is published only from --editions", text)
    code, text = go("--editions", exports, "--for-publishing", "night")
    check(code == 0 and "night-1.0.zip" in held() and "type=edition\n" in index(), "an edition from the Manager's exports", text)
    check("needs:" not in text, "its need is published, so nothing is said of it", text)
    piece(workspace, "tweaks", "later", "later-1.0.zip")
    code, text = go("--for-publishing", "later")
    check(code == 0 and "id=night\n" in index(), "a later publish keeps the edition", text)
    code, text = go("--withdraw", "night", "a test")
    check(code == 0 and "night-1.0.zip" not in held(), "an edition is withdrawn like any piece", text)

    ssl = openssl()
    if not ssl:
        print("no openssl with Ed25519: signing not tested")
        return
    key, public = os.path.join(root, "key.pem"), os.path.join(root, "public.pem")
    subprocess.run([ssl, "genpkey", "-algorithm", "ed25519", "-out", key], check=True, capture_output=True)
    subprocess.run([ssl, "pkey", "-in", key, "-pubout", "-out", public], check=True, capture_output=True)
    sign = ["sh", os.path.join(REPOSITORY, "tools", "catalogue_sign.sh"), key, ready]
    p = subprocess.run(sign, capture_output=True, text=True, env=dict(os.environ, OPENSSL=ssl))
    check(p.returncode != 0 and "key" in p.stderr and not os.path.exists(os.path.join(ready, "index.sig")),
          "a key the game does not have is refused", p.stdout + p.stderr)
    p = subprocess.run(sign, capture_output=True, text=True, env=dict(os.environ, OPENSSL=ssl, CATALOGUE_ANY_KEY="1"))
    check(p.returncode == 0, "the signing step", p.stdout + p.stderr)
    if p.returncode == 0:
        with open(os.path.join(ready, "index.sig"), "rb") as f:
            signature = f.read()
        check(len(signature) == 76 and signature[:4] == b"SDS1", "the signature's form")
        raw = os.path.join(root, "raw.sig")
        with open(raw, "wb") as f:
            f.write(signature[12:])
        v = subprocess.run([ssl, "pkeyutl", "-verify", "-rawin", "-pubin", "-inkey", public, "-sigfile", raw, "-in", os.path.join(ready, "index.txt")],
                           capture_output=True)
        check(v.returncode == 0, "it signs the index's exact bytes")
    # one command: no OPENSSL said, and the PATH's first openssls cannot sign; both indexes are signed
    weak = os.path.join(root, "weak")
    os.makedirs(weak)
    with open(os.path.join(weak, "openssl"), "w") as f:
        f.write("#!/bin/sh\nexit 1\n")
    os.chmod(os.path.join(weak, "openssl"), 0o755)
    old_ssl = os.path.join(root, "no-rawin")   # as 1.1.1: makes Ed25519 keys and has no pkeyutl -rawin
    os.makedirs(old_ssl)
    with open(os.path.join(old_ssl, "openssl"), "w") as f:
        f.write('#!/bin/sh\ncase " $* " in *" -rawin "*) echo "Option unknown option -rawin" >&2; exit 1;; esac\nexec "%s" "$@"\n' % shutil.which(ssl))
    os.chmod(os.path.join(old_ssl, "openssl"), 0o755)
    for old in ("index.sig", os.path.join("emergency", "index.sig")):
        if os.path.exists(os.path.join(ready, old)):
            os.remove(os.path.join(ready, old))
    env = dict(os.environ, CATALOGUE_ANY_KEY="1", PATH=os.pathsep.join((weak, old_ssl, os.path.dirname(shutil.which(ssl)), "/usr/bin", "/bin")))
    env.pop("OPENSSL", None)
    p = subprocess.run(sign, capture_output=True, text=True, env=env)
    signatures = [os.path.join(ready, "index.sig"), os.path.join(ready, "emergency", "index.sig")]
    check(p.returncode == 0 and all(os.path.exists(x) and os.path.getsize(x) == 76 for x in signatures), "one command signs both", p.stdout + p.stderr)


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

        publishing(root, workspace, run)
        pictures(root, run)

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
