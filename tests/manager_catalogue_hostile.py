#!/usr/bin/env python3
"""Spirited Drive Manager's Catalogue page against a hostile server, the whole program headless: an index older than the one seen, signed for
another text, cut, endless, too slow or redirected; a zip that is not the listed one, or is and holds a path out of the mod, a link or a bomb; a
picture too large; the window closed during a download that does not end; two Managers at once. In every case nothing is installed (or the
one good mod whole), nothing is written outside the player folder, no download is left behind, the reason is said and the window answers.

usage: manager_catalogue_hostile.py TNFS_LAUNCHER_CATALOGUE CATALOGUE_SIGN
(as manager_catalogue.py, whose helpers it uses). Standard library only. Nothing leaves this machine. Exit 0 when every case holds."""
import functools
import hashlib
import http.server
import io
import json
import os
import shutil
import signal
import subprocess
import sys
import tempfile
import threading
import time
import zipfile

sys.dont_write_bytecode = True
from manager_catalogue import PREFIX, check, entry, failures, note, png, publish, put

GOOD = ("mod.ini", "id=my-tweak\nname=My tweak\nversion=1.0\n")


class Hostile(http.server.SimpleHTTPRequestHandler):
    how = {}       # a path: what is done with it, else the file is served
    asked = threading.Event()   # a path of `how` was asked for
    other = ""     # another server
    both = None    # "together": no answer until as many ask as it waits for

    def do_GET(self):
        how = Hostile.how.get(self.path)
        if how is None:
            return super().do_GET()
        Hostile.asked.set()
        try:
            self.answer(how)
        except OSError:   # the Manager hung up
            pass
        self.close_connection = True

    def answer(self, how):
        if how.startswith("to:"):
            self.send_response(302)
            self.send_header("Location", how[3:].replace("OTHER", Hostile.other))
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        if how == "together":
            try:
                Hostile.both.wait()
            except threading.BrokenBarrierError:   # the other never asked: its own ending says why
                pass
        self.send_response(200)
        with open(self.translate_path(self.path), "rb") as f:
            data = f.read()
        if how in ("cut", "slow", "together"):
            self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        if how == "together":
            self.wfile.write(data)
        if how == "cut":
            self.wfile.write(data[:len(data) // 2])
        for i in range(600 if how == "slow" else 0):   # a byte now and then: never silent, never done
            self.wfile.write(data[i:i + 1])
            self.wfile.flush()
            time.sleep(0.1)
        while how == "endless":
            self.wfile.write(b"#" * 65536)

    def log_message(self, *args):
        pass


def serve_on(folder):
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Hostile, directory=folder))
    server.daemon_threads = True
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return "http://127.0.0.1:%d/" % server.server_address[1]


def zipped(*files):
    """a zip of (name or ZipInfo, text) pairs"""
    out = io.BytesIO()
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        for name, text in files:
            z.writestr(name, text)
    return out.getvalue()


def link(name):
    info = zipfile.ZipInfo(name)
    info.create_system = 3
    info.external_attr = 0o120777 << 16
    return info


def tree(folder):
    """every path under `folder` with its contents' hash"""
    found = {}
    for where, folders, files in os.walk(folder):
        for name in folders + files:
            path = os.path.join(where, name)
            data = b"" if os.path.isdir(path) else open(path, "rb").read()
            found[os.path.relpath(path, folder)] = hashlib.sha256(data).hexdigest()
    return found


def lines(out, head):
    return [l[len(head):] for l in out.splitlines() if l.startswith(head)]


class Case:
    """a player folder of its own that has seen a good index, serial 5, with my-tweak"""

    def __init__(self, manager, sign, root, base, serve):
        self.manager, self.sign, self.root, self.base, self.serve = manager, sign, root, base, serve
        self.player, seen = os.path.join(root, "home", "player"), os.path.join(root, "serve-seen")
        shutil.rmtree(os.path.join(root, "home"), ignore_errors=True)
        Hostile.how = {}
        self.zip = zipped(GOOD, ("readme.txt", "hi\n"))
        self.publish(5)
        if os.path.isdir(seen):   # each case starts from a copy
            shutil.copytree(seen, self.player)
            return
        os.makedirs(self.player)
        out = self.run()
        check(lines(out, "catalogue: ") == ["2026-12-13|ok"] and lines(out, "entry: ") == ["my-tweak|install|"], "the good index first", out)
        shutil.copytree(self.player, seen)

    def publish(self, serial, data=None, thumb=None, name="My tweak"):
        """the index with my-tweak, whose zip is `data`"""
        self.zip = data if data is not None else self.zip
        put(self.serve, "tag/a.zip", self.zip)
        self.key = publish(self.serve, self.sign, serial, [entry("my-tweak", name, "tweak", "1.0", self.zip, "tag/a.zip", thumb=thumb)])

    def start(self, *clicks, seconds=0):
        env = {k: v for k, v in os.environ.items() if k.lower() not in ("http_proxy", "https_proxy", "all_proxy")}
        env.update(SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy", TNFS_CATALOGUE_BASE=self.base, TNFS_CATALOGUE_KEY=self.key, TNFS_STATS_DRYRUN="0.19.0")
        if seconds:
            env["TNFS_CATALOGUE_SECONDS"] = str(seconds)
        args = [self.manager, "--data", self.root, "--user", self.player, "--game", os.path.join(self.root, "no game"), "--frames", "3"]
        for c in ("page_catalogue",) + clicks:
            args += ["--click", c]
        return subprocess.Popen(args, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, cwd=self.root)

    def run(self, *clicks, seconds=0):
        p = self.start(*clicks, seconds=seconds)
        try:
            out = p.communicate(timeout=90)[0]
        except subprocess.TimeoutExpired:
            p.kill()
            out = p.communicate()[0]
            check(False, "the Manager did not end (%s)" % (clicks,), out)
        check(p.returncode == 0, "the Manager ended with %s (%s)" % (p.returncode, clicks), out)
        return out

    def outside(self):
        """what is on the disk outside the player folder, the server's own files left out"""
        return {k: v for k, v in tree(self.root).items() if not k.startswith("serve") and not k.startswith(os.path.join("home", "player"))}

    def clean(self, what, out):
        """no mod, no download left"""
        mods = os.path.join(self.player, "mods")
        held = [k for k in (tree(mods) if os.path.isdir(mods) else {}) if k.split(os.sep)[0] != ".staging" and k != ".downloads"]
        check(held == [], "%s: mods holds %s" % (what, held), out)


def index_case(new, what, why, how=None, seconds=0, before=None):
    """the index the server now gives is refused for `why`; the one seen before stays"""
    c = new()
    kept, outside = tree(c.player).get("catalogue.cache"), c.outside()
    c.publish(6)
    if before:
        before(c)
    Hostile.how = how or {}
    out = c.run(seconds=seconds)
    check(lines(out, "catalogue: ") == ["2026-12-13|offline"] and lines(out, "entry: ") == ["my-tweak|install|"], "%s: the index seen before stays" % what, out)
    print("%s: %s" % (what, "; ".join(lines(out, "why: "))))
    check(any(why in l for l in lines(out, "why: ")), "%s: the reason: %s" % (what, lines(out, "why: ")), out)
    check(tree(c.player).get("catalogue.cache") == kept, "%s: the cached index changed" % what, out)
    check(c.outside() == outside, "%s: written outside the player folder" % what, out)
    c.clean(what, out)


def zip_case(new, what, why, data=None, how=None, seconds=0, served=None):
    """the listed zip is refused for `why`: `data` is listed and served, or `served` is served in its place"""
    c = new()
    c.publish(6, data)
    if served is not None:
        put(c.serve, "tag/a.zip", served)
    outside = c.outside()
    Hostile.how = how or {}
    out = c.run("install_my-tweak", seconds=seconds)
    said = lines(out, "catalogue install: ")
    print("%s: %s" % (what, "; ".join(said)))
    check(len(said) == 1 and why in said[0], "%s: the reason: %s" % (what, said), out)
    check(lines(out, "entry: ") == ["my-tweak|install|"], "%s: still offered" % what, out)
    check(c.outside() == outside, "%s: written outside the player folder" % what, out)
    c.clean(what, out)


def index_cases(new, serve):
    def other_signature(c):
        with open(os.path.join(serve, "index", "index.sig"), "rb") as f:
            old = f.read()
        c.publish(7)
        put(serve, "index/index.sig", old)

    def signature_of(change):
        def before(c):
            with open(os.path.join(serve, "index", "index.sig"), "rb") as f:
                sig = f.read()
            put(serve, "index/index.sig", change(sig))
        return before

    index = "/index/index.txt"
    index_case(new, "an older index", "older than the one seen before", before=lambda c: c.publish(4))
    index_case(new, "another index's signature", "could not be checked", before=other_signature)
    index_case(new, "a short signature", "could not be checked", before=signature_of(lambda s: s[:-1]))
    index_case(new, "a long signature", "larger than", before=signature_of(lambda s: s + b"x"))
    index_case(new, "an endless index", "larger than", how={index: "endless"})
    index_case(new, "an endless signature", "larger than", how={"/index/index.sig": "endless"})
    index_case(new, "a cut index", "before the end", how={index: "cut"})
    index_case(new, "a slow index", "timed out", how={index: "slow"}, seconds=2)
    index_case(new, "another server's index", "could not be checked", how={index: "to:OTHERevil.txt"})
    index_case(new, "a redirect without end", "without end", how={index: "to:" + index})
    index_case(new, "a redirect to a file", "not allowed", how={index: "to:file:///etc/hosts"})


def zip_cases(new):
    good = zipped(GOOD, ("readme.txt", "hi\n"))
    changed = good[:-1] + bytes([good[-1] ^ 1])
    listed = "not the file the catalogue lists"
    path = "/tag/a.zip"
    zip_case(new, "another file of the same size", listed, served=changed)
    zip_case(new, "a shorter file", listed, served=good[:-1])
    zip_case(new, "a longer file", "larger than", served=good + b"x")
    zip_case(new, "an endless file", "larger than", how={path: "endless"})
    zip_case(new, "a cut file", "before the end", how={path: "cut"})
    zip_case(new, "a slow file", "timed out", how={path: "slow"}, seconds=2)
    zip_case(new, "another server's file", listed, how={path: "to:OTHERevil.zip"})
    zip_case(new, "a redirect to a file", "not allowed", how={path: "to:file:///etc/hosts"})
    # the listed file itself is hostile: the publisher's key was used for it
    zip_case(new, "a path up", "", data=zipped(GOOD, ("../../../up.txt", "x")))
    zip_case(new, "a path up inside", "", data=zipped(GOOD, ("data/../../../../up.txt", "x")))
    zip_case(new, "an absolute path", "", data=zipped(GOOD, ("/tmp/tnfs-hostile.txt", "x")))
    zip_case(new, "a Windows path", "", data=zipped(GOOD, ("C:\\up.txt", "x")))
    zip_case(new, "a link", "", data=zipped(GOOD, (link("readme.txt"), "../../../../up.txt")))
    zip_case(new, "a bomb", "", data=zipped(GOOD, ("readme.txt", b"\0" * (32 << 20))))
    zip_case(new, "no zip", "", data=b"not a zip\n")
    zip_case(new, "another mod", "the catalogue lists", data=zipped(("mod.ini", "id=other\nname=Other\nversion=1.0\n")))


def picture_cases(new, serve):
    def case(what, listed, served=None, how=None):
        c = new()
        put(serve, "tag/thumb.png", listed if served is None else served)
        c.publish(6, thumb=("tag/thumb.png", listed))
        Hostile.how = how or {}
        out = c.run()
        check(lines(out, "catalogue: ") == ["2026-12-13|ok"] and lines(out, "entry: ") == ["my-tweak|install|"], "%s: listed with no picture" % what, out)
        check(os.listdir(os.path.join(c.player, "catalogue.thumbs")) == [], "%s: kept" % what, out)
        c.clean(what, out)

    small = png(64, 32)
    case("a picture of 20000 x 20000", png(1, 1)[:16] + b"\0\0\x4e\x20" * 2 + png(1, 1)[24:])
    case("another picture", small, served=png(64, 33))
    case("an endless picture", small, how={"/tag/thumb.png": "endless"})
    case("a picture that is none", b"GIF89a")

    c = new()   # one the index says is larger than any may be: the whole index is refused
    big = b"\0" * (300 << 10)
    put(serve, "tag/thumb.png", big)
    c.publish(6, thumb=("tag/thumb.png", big))
    out = c.run()
    check(lines(out, "catalogue: ") == ["2026-12-13|offline"] and lines(out, "why: ") != [], "a picture listed too large", out)


def window_cases(new):
    c = new()   # another page is opened while the zip is on its way
    Hostile.how = {"/tag/a.zip": "slow"}
    out = c.run("install_my-tweak", "now:page_installed", "now:page_catalogue", seconds=3)
    check(lines(out, "page: ")[-2:] == ["Mods", "Catalogue"], "the pages change during a download: %s" % lines(out, "page: "), out)

    for what, path, clicks in (("the index", "/index/index.txt", ()), ("a zip", "/tag/a.zip", ("install_my-tweak",))):
        c = new()
        Hostile.asked.clear()
        Hostile.how = {path: "slow"}
        p = c.start(*clicks)
        check(Hostile.asked.wait(60), "%s was not asked for" % what)
        time.sleep(0.5)
        p.send_signal(signal.SIGTERM)   # SDL's quit, as the window's close button
        began = time.monotonic()
        try:
            out = p.communicate(timeout=20)[0]
        except subprocess.TimeoutExpired:
            p.kill()
            out = p.communicate()[0]
        took = time.monotonic() - began
        check(took < 10, "closed during %s that does not end: %.0f s" % (what, took), out)
        c.clean("closed during " + what, out)


def two_managers(new):
    c = new()
    # the zip is held until both have asked for it: a Manager that draws its page after the other's install finds no button to click
    Hostile.both = threading.Barrier(2, timeout=60)
    Hostile.how = {"/tag/a.zip": "together"}
    both = [c.start("install_my-tweak") for _ in range(2)]
    outs = [p.communicate(timeout=90)[0] for p in both]
    Hostile.how = {}
    check([p.returncode for p in both] == [0, 0], "two Managers ended with %d and %d" % tuple(p.returncode for p in both), "".join(outs))
    said = [lines(o, "catalogue install: ") for o in outs]
    check(["Installed My tweak 1.0."] in said, "two Managers: %s" % said, "".join(outs))
    out = c.run()
    check(lines(out, "entry: ") == ["my-tweak|installed|"], "after two Managers", out)
    held = sorted(k for k in tree(os.path.join(c.player, "mods")) if k.split(os.sep)[0] != ".staging" and k != ".downloads")   # .staging keeps the lock's file
    check(held == ["my-tweak", os.path.join("my-tweak", "mod.ini"), os.path.join("my-tweak", "readme.txt")], "two Managers left %s" % held, out)


def main(manager, sign):
    with tempfile.TemporaryDirectory() as root:
        serve, evil = os.path.join(root, "serve"), os.path.join(root, "serve-other")
        for d in (os.path.join(serve, "index"), os.path.join(serve, "tag"), os.path.join(serve, "api"), evil):
            os.makedirs(d)
        put(serve, "api/catalogue", json.dumps({"url": PREFIX}).encode())
        put(evil, "evil.txt", b"format=1\nserial=9\ndate=2026-12-13\n")
        put(evil, "evil.zip", zipped(("mod.ini", "id=evil\nname=Evil\nversion=1.0\n")))
        base, Hostile.other = serve_on(serve), serve_on(evil)
        new = functools.partial(Case, manager, sign, root, base, serve)
        index_cases(new, serve)
        zip_cases(new)
        picture_cases(new, serve)
        window_cases(new)
        two_managers(new)
    for f in failures:
        note("manager_catalogue_hostile FAILED: " + f)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])))
