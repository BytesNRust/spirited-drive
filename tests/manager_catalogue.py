#!/usr/bin/env python3
"""Spirited Drive Manager's Catalogue page, headless, against a signed index on a server of this script's own on 127.0.0.1: nothing is asked
before the page is opened, entries say what they need, the filters, Install (and over a mod installed by hand it asks), the thumbnail, the
catalogue cached for offline use, a bad signature, Update when the listed zip changes and a withdrawn one.

usage: manager_catalogue.py TNFS_LAUNCHER_CATALOGUE CATALOGUE_SIGN
(the launcher built with TNFS_CATALOGUE_PAGE and TNFS_CATALOGUE_TEST; tests/catalogue_sign.c)
Standard library only. Nothing leaves this machine. Exit 0 when every case holds."""
import functools
import hashlib
import http.server
import json
import os
import struct
import subprocess
import sys
import tempfile
import threading
import time
import zipfile
import zlib

PREFIX = "https://github.com/BytesNRust/spirited-drive-catalogue/releases/download/"
failures = []


def gate(what):
    """the one kind of line the Gate's public log prints (tools/ci_gate_notes.sh): a check's own name, never what the program said"""
    print("GATE-LOG: catalogue: " + " ".join(what.split()), file=sys.stderr, flush=True)


def died(kind, error, trace):
    """a test that ends on an exception names its kind and the line, then says the rest as ever"""
    while trace.tb_next is not None and os.path.dirname(os.path.abspath(trace.tb_next.tb_frame.f_code.co_filename)) == os.path.dirname(os.path.abspath(__file__)):
        trace = trace.tb_next
    gate("%s at %s line %d" % (kind.__name__, os.path.basename(trace.tb_frame.f_code.co_filename), trace.tb_lineno))
    sys.__excepthook__(kind, error, trace)


sys.excepthook = died


def check(ok, what, out=""):
    if not ok:
        failures.append(what)
        gate(what.split("[")[0].rstrip(" :"))   # the lists a name ends on are what the program said
        print("FAIL: " + what + "\n" + out, file=sys.stderr, flush=True)


def note(line):
    print(line, file=sys.stderr)
    summary = os.environ.get("GITHUB_STEP_SUMMARY")
    if summary:
        with open(summary, "a") as f:
            f.write(line + "\n")


def report(failed, seen):
    line = "manager_catalogue FAILED: " + "; ".join(failed) + " | server saw: %s" % seen
    note(line)   # a CI job that prints no test output shows it on the run page


class Server(http.server.SimpleHTTPRequestHandler):
    seen = []
    late = 0.0   # seconds the index is held back
    refuse = 0   # requests for the index answered 503
    drop = 0   # requests for the index closed with no answer (a fetch that fails by itself, as on a loaded CI Mac)
    planned = False   # this script asked for a refusal: its retry is not written to the summary
    refused = False   # the run going on was answered with that 503

    def do_GET(self):
        Server.seen.append(self.path)
        if Server.drop and self.path.startswith("/index/"):
            Server.drop -= 1
            self.close_connection = True
            return
        if Server.refuse and self.path.startswith("/index/"):
            Server.refuse -= 1
            Server.refused = True
            self.send_error(503)
            return
        if Server.late and self.path.startswith("/index/"):
            time.sleep(Server.late)
        super().do_GET()

    def log_message(self, *args):
        pass


def png(width, height):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    rows = (b"\0" + b"\x80\x40\x20" * width) * height
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b"")


def put(serve, name, data):
    with open(os.path.join(serve, name), "wb") as f:
        f.write(data)


def mod_zip(serve, name, version):
    path = os.path.join(serve, "tag", name)
    with zipfile.ZipFile(path, "w") as z:
        z.writestr("mod.ini", "id=my-tweak\nname=My tweak\nversion=%s\n" % version)
        z.writestr("readme.txt", "hi\n")
    with open(path, "rb") as f:
        return f.read()


def entry(ident, name, kind, version, data, url, fmt=1, cd="no", thumb=None):
    text = ("[entry]\nid=%s\nname=%s\ntype=%s\nversion=%s\nformat=%d\nauthor=Ann\nlicence=CC0-1.0\nrequires_cd=%s\nsize=%d\nsha256=%s\n"
            "url=%s%s\n") % (ident, name, kind, version, fmt, cd, len(data), hashlib.sha256(data).hexdigest(), PREFIX, url)
    if thumb:
        text += "thumb_url=%s%s\nthumb_size=%d\nthumb_sha256=%s\n" % (PREFIX, thumb[0], len(thumb[1]), hashlib.sha256(thumb[1]).hexdigest())
    return text


def publish(serve, sign, serial, entries, spoil=False, date="2026-12-13"):
    index = os.path.join(serve, "index", "index.txt")
    with open(index, "w") as f:
        f.write("format=1\nserial=%d\ndate=%s\n" % (serial, date) + "".join(entries))
    key = subprocess.run([sign, index, index[:-3] + "sig"], check=True, capture_output=True, text=True).stdout.strip()
    if spoil:
        with open(index, "a") as f:
            f.write("# changed after signing\n")
    return key


def main(manager, sign):
    with tempfile.TemporaryDirectory() as root:
        serve, player = os.path.join(root, "serve"), os.path.join(root, "player")
        for d in (os.path.join(serve, "index"), os.path.join(serve, "tag"), os.path.join(serve, "api"), player):
            os.makedirs(d)
        one, two = mod_zip(serve, "one.zip", "1.0"), mod_zip(serve, "two.zip", "2.0")
        put(serve, "api/catalogue", json.dumps({"url": PREFIX}).encode())
        picture = png(64, 32)
        put(serve, "tag/thumb.png", picture)
        others = [entry("cd-car", "CD car", "car", "1", one, "tag/one.zip", cd="yes"),
                  entry("future", "Future track", "track", "1", one, "tag/one.zip", fmt=9)]
        first = [entry("my-tweak", "My tweak", "tweak", "1.0", one, "tag/one.zip", thumb=("tag/thumb.png", picture))] + others
        key = publish(serve, sign, 3, first)
        server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Server, directory=serve))
        server.daemon_threads = True
        threading.Thread(target=server.serve_forever, daemon=True).start()
        base = "http://127.0.0.1:%d/" % server.server_address[1]

        retried = []

        def run(*clicks, url=base, page="page_catalogue", fails=False, again=False):
            env = {k: v for k, v in os.environ.items() if k.lower() not in ("http_proxy", "https_proxy", "all_proxy")}
            env.update(SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy", TNFS_CATALOGUE_BASE=url, TNFS_CATALOGUE_KEY=key, TNFS_STATS_DRYRUN="0.19.0")
            args = [manager, "--data", root, "--user", player, "--game", os.path.join(root, "no game"), "--frames", "3"]
            for c in ((page,) if page else ()) + clicks:
                if c.startswith("type:"):
                    args += ["--type", c[5:]]
                else:
                    args += ["--click", c]
            # from a folder with no original/: the development build finds no CD
            Server.refused = False
            p = subprocess.run(args, env=env, capture_output=True, text=True, timeout=90, cwd=root)
            out = p.stdout + p.stderr
            # a fetch that should have worked and did not: the cached entries stay up, so the run is made again. The refusal this script asks for
            # spends nothing; a fetch that failed by itself (a loaded CI Mac) is retried once, said
            # a run that is to end on a bad signature (fails) has to have got that far: a fetch that failed first is made again like any other
            unread = any(l.startswith("catalogue: ") and l.endswith(("|offline", "|none")) for l in out.splitlines())
            if url == base and unread and not (fails and "could not be checked" in out):
                why = "".join(l for l in out.splitlines() if l.startswith("why: "))
                if Server.refused:
                    retried.append(why)
                    return run(*clicks, url=url, page=page, again=again)
                if not again:
                    if not Server.planned:   # the case this script sets up with a planned refusal is not news
                        note("manager_catalogue ran a step again after a failed fetch: " + why)
                    return run(*clicks, url=url, page=page, again=True)
            check(p.returncode == 0, "the Manager ended with %d (%s)" % (p.returncode, clicks), out)
            return out

        def lines(out, head):
            return [l[len(head):] for l in out.splitlines() if l.startswith(head)]

        out = run(page=None)
        check(Server.seen == [], "asked %s before the page was opened" % Server.seen, out)

        out = run()
        check(lines(out, "catalogue: ") == ["2026-12-13|ok"], "the catalogue line", out)
        check(lines(out, "page title: ")[-1:] == ["CATALOGUE (BETA)"] and lines(out, "catalogue note: ") == ["Beta: new and still changing."],
              "the page says it is a beta: %r %r" % (lines(out, "page title: "), lines(out, "catalogue note: ")), out)
        check(lines(out, "entry: ") == ["cd-car|needs-cd|", "future|needs-newer|", "my-tweak|install|thumb"], "the entries", out)
        check(Server.seen[:1] == ["/api/catalogue"], "the address is asked first, with nothing about the player: %s" % Server.seen, out)
        os.remove(os.path.join(serve, "api", "catalogue"))
        out = run()
        check(lines(out, "catalogue: ") == ["2026-12-13|ok"], "the API down: the address it gave last serves", out)

        out = run("catalogue_search", "type:future")
        check(lines(out, "entry: ") == ["future|needs-newer|"], "the search", out)
        out = run("catalogue_type", "catalogue_type_car")
        check(lines(out, "entry: ") == ["cd-car|needs-cd|"], "the type filter", out)

        out = run("install_my-tweak")
        check(lines(out, "catalogue install: ") == ["Installed My tweak 1.0."], "install", out)
        count = "stats: dry run, would send catalogue_install v=0.19.0"
        with open(os.path.join(player, "stats.cfg")) as f:   # the count's flag, written when it is sent (a dry run here: nothing goes out)
            check("catalogue_install=1" in f.read().splitlines(), "the first install from the catalogue is counted", out)
        check("my-tweak|installed|thumb" in lines(out, "entry: "), "installed is said", out)
        check(os.path.isfile(os.path.join(player, "mods", "my-tweak", "mod.ini")), "no mod folder", out)

        # the same id installed by hand, another version offered: asked first, and kept when the answer is no
        second = [entry("my-tweak", "My tweak", "tweak", "2.0", two, "tag/two.zip")] + others
        publish(serve, sign, 4, second)
        os.remove(os.path.join(player, "catalogue.installed"))
        Server.refuse, Server.planned = 1, True   # one fetch fails: the run is made again, and what the Manager said of the failed one is kept
        out = run("install_my-tweak", "replace_no")
        check(len(retried) == 1 and retried[0].startswith("why: "), "the failed fetch is said: %s" % retried, out)
        Server.planned = False
        check(lines(out, "catalogue install: ") == [], "installed without a yes", out)
        check("my-tweak|install|" in lines(out, "entry: "), "still offered", out)
        out = run("install_my-tweak", "replace_yes")
        check(lines(out, "catalogue install: ") == ["Installed My tweak 2.0."], "replace", out)

        # the zip listed differs from the one installed: Update, on both pages, counted; only the Catalogue page asks the server for the index
        three = mod_zip(serve, "three.zip", "2.1")
        third = [entry("my-tweak", "My tweak", "tweak", "2.1", three, "tag/three.zip")] + others
        publish(serve, sign, 5, third)
        Server.drop, Server.refuse, Server.planned = 1, 1, True   # a later step's failed fetch is made again too, even with one of its own before the refusal
        out = run()
        check(len(retried) == 2, "the later failed fetch is made again: %s" % retried, out)
        Server.planned = False
        check("my-tweak|update|" in lines(out, "entry: "), "an update is said", out)
        check(lines(out, "update: ") == ["my-tweak"] and lines(out, "updates: ") == ["1"], "the update is counted", out)
        del Server.seen[:]
        out = run(page="page_installed")
        check(lines(out, "update: ") == ["my-tweak"], "the Mods page says it from the cached catalogue", out)
        check(Server.seen == [], "the Mods page asked %s" % Server.seen, out)
        out = run("update_my-tweak", page="page_installed")
        check(lines(out, "update: ") == [] and lines(out, "updates: ") == ["0"], "updated from the Mods page", out)
        check(any(l.endswith("|2.1") or "|2.1|" in l for l in out.splitlines()), "2.1 is not listed", out)

        # the installed zip is withdrawn: said with its reason, removed only when asked
        gone = "[withdrawn]\nid=my-tweak\nsha256=%s\nreason=breaks saves\n" % hashlib.sha256(three).hexdigest()
        publish(serve, sign, 6, others + [gone])
        out = run()
        check(lines(out, "withdrawn: ") == ["my-tweak|breaks saves"], "the withdrawal is said", out)
        out = run(page="page_installed")
        check(lines(out, "withdrawn: ") == ["my-tweak|breaks saves"], "the Mods page says the withdrawal", out)
        # the fetched index takes the cached one's place while the Mods page is up: its rows' reasons are the new one's
        Server.late = 1.0
        out = run("now:page_installed")
        Server.late = 0.0
        check(lines(out, "withdrawn: ") == ["my-tweak|breaks saves"], "the swap under the Mods page", out)
        check(os.path.isfile(os.path.join(player, "mods", "my-tweak", "mod.ini")), "removed without being asked", out)
        out = run("remove_my-tweak", "remove_yes", page="page_installed")
        check(lines(out, "withdrawn: ") == [] and not os.path.exists(os.path.join(player, "mods", "my-tweak")), "uninstall", out)
        publish(serve, sign, 7, third)
        out = run()

        out = run(url="http://127.0.0.1:9/")
        check(lines(out, "catalogue: ") == ["2026-12-13|offline"], "offline shows the cached one", out)
        check(len(lines(out, "entry: ")) == 3, "offline entries", out)

        # an index past 60 days is said to be perhaps out of date; a fresh one is not
        today = time.strftime("%Y-%m-%d", time.gmtime())
        publish(serve, sign, 8, third, date=today)
        out = run()
        check(lines(out, "catalogue: ") == [today + "|ok"] and "catalogue: old" not in out and lines(out, "age: ") == [], "a fresh index is not old", out)
        publish(serve, sign, 9, third, date="2000-01-01")
        out = run()
        check(lines(out, "catalogue: ") == ["2000-01-01|ok"] and lines(out, "age: ") == ["may be out of date"], "an old index is said", out)
        publish(serve, sign, 10, third)
        out = run()

        publish(serve, sign, 11, first, spoil=True)
        Server.drop, Server.planned = 1, True   # a fetch that fails by itself is made again here too: it says nothing of the signature
        out = run(fails=True)
        Server.planned = False
        check(lines(out, "catalogue: ") == ["2026-12-13|offline"] and "could not be checked" in out, "a bad signature keeps the cached one", out)
        os.remove(os.path.join(player, "catalogue.cache"))
        Server.drop, Server.planned = 1, True
        out = run(fails=True)
        Server.planned = False
        check(lines(out, "catalogue: ") == ["|none"] and lines(out, "entry: ") == [] and "could not be checked" in out, "a bad signature shows nothing", out)
        server.shutdown()
    if failures:   # the first line a log shows: which checks failed, and the requests the server saw (the retry's log keeps only the test's name)
        report(failures, Server.seen)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])))
