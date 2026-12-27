#!/usr/bin/env python3
"""tools/udp_delay_proxy.py between a client and an echo server: the round trip takes twice the delay, both ways keep their sender, loss=100 passes nothing."""
import os
import socket
import subprocess
import sys
import threading
import time

PROXY = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools", "udp_delay_proxy.py")


def echo(sock):
    while True:
        try:
            data, who = sock.recvfrom(2048)
        except OSError:
            return
        sock.sendto(who[1].to_bytes(2, "big") + data, who)


def start(server_port, *options):
    proc = subprocess.Popen([sys.executable, "-I", PROXY, "--listen", "0", "--to", str(server_port), *options], stdout=subprocess.PIPE, text=True)
    line = proc.stdout.readline()
    assert line.startswith("listening "), "no listening line: %r" % line
    return proc, int(line.split()[1])


def ask(port, sock, data, wait):
    sock.settimeout(wait)
    t0 = time.monotonic()
    sock.sendto(data, ("127.0.0.1", port))
    try:
        reply, who = sock.recvfrom(2048)
    except socket.timeout:
        return None, None, wait
    assert who[1] == port, who
    return int.from_bytes(reply[:2], "big"), reply[2:], time.monotonic() - t0


def main():
    server = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    server.bind(("127.0.0.1", 0))
    threading.Thread(target=echo, args=(server,), daemon=True).start()
    target = server.getsockname()[1]
    one, two = (socket.socket(socket.AF_INET, socket.SOCK_DGRAM) for _ in range(2))
    proc, port = start(target, "--delay", "100")
    try:
        seen = []
        for sock, data in ((one, b"first"), (two, b"second"), (one, b"third")):
            source, back, took = ask(port, sock, data, 3)
            assert back == data, (data, back)
            assert 0.19 <= took < 2.0, took
            seen.append(source)
        assert seen[0] == seen[2] != seen[1], "each client keeps its own port at the server: %s" % seen
    finally:
        proc.kill()
    proc, port = start(target, "--loss", "100")
    try:
        assert ask(port, one, b"lost", 0.5)[1] is None
    finally:
        proc.kill()
    proc, port = start(target, "--stall-every", "1", "--stall", "600")
    try:
        worst = 0.0
        for _ in range(20):
            worst = max(worst, ask(port, one, b"tick", 3)[2])
            time.sleep(0.1)
        assert worst >= 0.3, "no stall seen: %.3f s" % worst
    finally:
        proc.kill()
    print("ok")


main()
