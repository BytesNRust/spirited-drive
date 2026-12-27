#!/usr/bin/env python3
"""A bad network on one machine, for tests: a UDP relay on 127.0.0.1 between a game's guests and its host that holds
every datagram back, and may spread the delay, drop or stall. The host sees one port per guest, the guests see only
the relay's port. Nothing of the machine's own network set up is touched.

usage: udp_delay_proxy.py --to HOST_PORT [--listen PORT] [--delay MS] [--jitter MS] [--loss PERCENT]
                          [--stall-every S --stall MS] [--seed N]
--delay is one way (the round trip takes twice it); --jitter spreads each datagram's delay by up to that much either
way (datagrams may then pass each other); a stall holds everything for --stall ms once every --stall-every seconds.
Prints "listening PORT", then runs until it is killed."""
import argparse
import heapq
import itertools
import random
import select
import socket
import time


def bound(port):
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.bind(("127.0.0.1", port))
    return s


def main():
    a = argparse.ArgumentParser()
    a.add_argument("--to", type=int, required=True)
    a.add_argument("--listen", type=int, default=0)
    a.add_argument("--delay", type=float, default=0)
    a.add_argument("--jitter", type=float, default=0)
    a.add_argument("--loss", type=float, default=0)
    a.add_argument("--stall-every", type=float, default=0)
    a.add_argument("--stall", type=float, default=0)
    a.add_argument("--seed", type=int, default=1)
    opt = a.parse_args()
    chance = random.Random(opt.seed)
    front = bound(opt.listen)
    print("listening %d" % front.getsockname()[1], flush=True)
    ups, guests = {}, {}   # guest address -> the socket to the host, and back
    queue, order = [], itertools.count()
    start = time.monotonic()
    while True:
        now = time.monotonic()
        while queue and queue[0][0] <= now:
            _, _, out, data, to = heapq.heappop(queue)
            try:
                out.sendto(data, to)
            except OSError:
                pass   # nobody there any more: a datagram lost, as on a network
        wait = max(0.0, queue[0][0] - now) if queue else None
        ready, _, _ = select.select([front, *guests], [], [], wait)
        for sock in ready:
            try:
                data, who = sock.recvfrom(65535)
            except OSError:
                continue
            if sock is front:
                if who not in ups:
                    ups[who] = bound(0)
                    guests[ups[who]] = who
                out, to = ups[who], ("127.0.0.1", opt.to)
            else:
                out, to = front, guests[sock]
            if chance.uniform(0, 100) < opt.loss:
                continue
            now = time.monotonic()
            due = now + max(0.0, opt.delay + chance.uniform(-opt.jitter, opt.jitter)) / 1000.0
            if opt.stall_every > 0:
                into = (due - start) % opt.stall_every
                if due - start >= opt.stall_every and into < opt.stall / 1000.0:
                    due += opt.stall / 1000.0 - into
            heapq.heappush(queue, (due, next(order), out, data, to))


if __name__ == "__main__":
    main()
