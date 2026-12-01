#!/usr/bin/env python3
"""The usage statistics POST end to end against a server of this script's own on 127.0.0.1: the body arrives byte for byte as JSON, the answer's status
comes back, no redirect is followed, nothing listening is 0, and with TNFS_NO_SEND (or in a development build) nothing arrives at all.

usage: usage_send.py RELEASE_PROGRAM DEV_PROGRAM   (tests/test_usage_send.c built with TNFS_USAGE_TEST, with and without TNFS_RELEASE_BUILD)
Standard library only. Nothing leaves this machine. Exit 0 when every case holds."""
import http.server
import os
import socket
import subprocess
import sys
import threading

BODY = '{"id":"00010f10abcdefff0102030405060708","v":"0.13.0","p":"linux","events":[{"type":"session_end","ts":1,"seconds":2,"races":0}]}'
failures = []


def check(ok, what):
    if not ok:
        failures.append(what)
        print("FAIL: " + what, file=sys.stderr)


class Server(http.server.BaseHTTPRequestHandler):
    status = 204
    seen = []

    def do_POST(self):
        length = int(self.headers.get("Content-Length", 0))
        Server.seen.append((self.path, self.headers.get("Content-Type"), self.headers.get("User-Agent"), self.rfile.read(length)))
        self.send_response(Server.status)
        if Server.status == 301:
            self.send_header("Location", "/elsewhere")
        self.send_header("Content-Length", "0")
        self.end_headers()

    def log_message(self, *args):
        pass


def run(program, url, no_send=False):
    env = dict(os.environ, TNFS_USAGE_API_URL=url)
    env.pop("TNFS_NO_SEND", None)   # ctest sets it for everything; this script asks its own server on purpose
    if no_send:
        env["TNFS_NO_SEND"] = "1"
    p = subprocess.run([program, BODY], env=env, capture_output=True, text=True, timeout=60)
    check(p.returncode == 0, "the program ended with %d" % p.returncode)
    return p.stdout.strip()


def main(release, dev):
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Server)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    url = "http://127.0.0.1:%d/spirited-drive/v2/events" % server.server_address[1]
    for status in (204, 400, 404, 429, 500, 301):
        Server.status, Server.seen = status, []
        out = run(release, url)
        check(out == "answer %d" % status, "status %d: %r" % (status, out))
        check(len(Server.seen) == 1, "status %d: %d requests" % (status, len(Server.seen)))
        if Server.seen:
            path, kind, agent, body = Server.seen[0]
            check(path == "/spirited-drive/v2/events", "path %r" % path)
            check(kind == "application/json", "content type %r" % kind)
            check(agent == "spirited-drive", "user agent %r" % agent)
            check(body == BODY.encode(), "body %r" % body)
    Server.status, Server.seen = 204, []
    # the largest body a batch makes arrives whole
    Server.status, Server.seen = 204, []
    big = '{"x":"' + "a" * 16370 + '"}'
    p = subprocess.run([release, big], env=dict({k: v for k, v in os.environ.items() if k != "TNFS_NO_SEND"}, TNFS_USAGE_API_URL=url),
                       capture_output=True, text=True, timeout=60)
    check(p.stdout.strip() == "answer 204", "large body: %r" % p.stdout)
    check([s[3] for s in Server.seen] == [big.encode()], "large body arrived: %r" % [len(s[3]) for s in Server.seen])
    Server.status, Server.seen = 204, []
    check(run(release, url, no_send=True) == "answer 0", "TNFS_NO_SEND must answer 0")
    check(run(dev, url) == "answer 0", "a development build must answer 0")
    check(run(release, "https://example.invalid/") == "answer 0", "the test build reaches this machine only")
    check(not Server.seen, "something arrived that must not: %r" % Server.seen)
    server.shutdown()
    server.server_close()
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        closed = "http://127.0.0.1:%d/x" % s.getsockname()[1]
    check(run(release, closed) == "answer 0", "nothing listening must answer 0")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:3]))
