#!/usr/bin/env python3
"""The Manager's catalogue downloads end to end against a server of this script's own on 127.0.0.1 (tests/test_catalogue_get.c built with
TNFS_CATALOGUE_TEST writes what it serves).

tests/test_catalogue_model.c runs under it too, with the zips of zips().

usage: catalogue_get.py PROGRAM
Standard library only. Nothing leaves this machine. Exit status is the program's."""
import functools
import http.server
import os
import subprocess
import sys
import tempfile
import threading
import time
import zipfile


class Server(http.server.SimpleHTTPRequestHandler):
    def do_GET(self):
        if self.path.startswith("/redirect/"):   # as a GitHub release asset does
            self.send_response(302)
            self.send_header("Location", "/tag/" + self.path[len("/redirect/"):])
            self.send_header("Content-Length", "0")
            self.end_headers()
        elif self.path.startswith("/endless/"):
            self.send_response(200)
            self.send_header("Connection", "close")
            self.end_headers()
            try:
                while True:
                    self.wfile.write(b"x" * 4096)
                    time.sleep(0.01)
            except OSError:
                pass
        elif self.path.startswith("/silent/"):
            time.sleep(20)
        else:
            super().do_GET()

    def log_message(self, *args):
        pass


def zips(folder):
    """tag/tweak.zip and tag/newer.zip (the mod my-tweak, 1.0 and 2.0), tag/edition.zip (an edition that needs it), tag/lonely.zip (one that needs a mod
    nobody has) and tag/junk.zip, which is no zip"""
    for name, version in (("tweak.zip", "1.0"), ("newer.zip", "2.0")):
        with zipfile.ZipFile(os.path.join(folder, name), "w") as z:
            z.writestr("mod.ini", "id=my-tweak\nname=My tweak\nversion=%s\n" % version)
            z.writestr("readme.txt", "hi\n")
    for name, mod, needs in (("edition.zip", "my-edition", "my-tweak"), ("lonely.zip", "lonely", "nowhere")):
        with zipfile.ZipFile(os.path.join(folder, name), "w") as z:
            z.writestr("mod.ini", "id=%s\nname=My edition\nversion=1.0\ntype=edition\nneeds=%s\n" % (mod, needs))
            z.writestr("edition.ini", "name=My edition\ncars=rx7\ntracks=city\ntweaks=%s\n" % needs)
    with open(os.path.join(folder, "junk.zip"), "w") as f:
        f.write("not a zip\n")


def main(program):
    with tempfile.TemporaryDirectory() as root:
        serve, player = os.path.join(root, "serve"), os.path.join(root, "player")
        for d in (os.path.join(serve, "index"), os.path.join(serve, "tag"), os.path.join(serve, "api"), player):
            os.makedirs(d)
        zips(os.path.join(serve, "tag"))
        server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Server, directory=serve))
        server.daemon_threads = True
        threading.Thread(target=server.serve_forever, daemon=True).start()
        base = "http://127.0.0.1:%d/" % server.server_address[1]
        env = {k: v for k, v in os.environ.items() if k.lower() not in ("http_proxy", "https_proxy", "all_proxy")}
        return subprocess.run([program, base, serve, player], env=env, timeout=300).returncode


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
