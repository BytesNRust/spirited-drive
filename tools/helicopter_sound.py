#!/usr/bin/env python3
"""The police helicopter's loop (data/sounds/helicopter.wav), made from nothing but sums and fixed dice: no recording in it.

    helicopter_sound.py OUT.wav

Two seconds at 22050 Hz, mono, 16-bit, every part a whole number of turns long, so the end meets the start:
- the main rotor: BEATS blade passes, each a low thump that falls in pitch and a slap of noise;
- the air it moves: soft noise that swells with each pass;
- the tail rotor's buzz and the turbine's thin whine.
The standard library only; the run is the same every time.
"""
import math
import random
import struct
import sys
import wave

RATE, SECONDS, BEATS = 22050, 2, 26
N = RATE * SECONDS
PEAK = 0.85         # of full scale


def band(dice, low, high):
    """Noise between two frequencies (one-pole filters run twice round, so it loops)."""
    white = [dice.uniform(-1, 1) for _ in range(N)]
    a, b = (1 - math.exp(-2 * math.pi * f / RATE) for f in (high, low))
    smooth = slow = 0.0
    out = [0.0] * N
    for k in range(2 * N):
        smooth += a * (white[k % N] - smooth)
        slow += b * (smooth - slow)
        out[k % N] = smooth - slow
    top = max(abs(v) for v in out)
    return [v / top for v in out]


def main():
    dice = random.Random(1995)
    air, slap = band(dice, 120, 900), band(dice, 500, 3500)
    beat = N / BEATS
    out = [0.0] * N
    for i in range(N):
        t = i / RATE
        out[i] += 0.10 * math.sin(2 * math.pi * 92 * t) + 0.05 * math.sin(2 * math.pi * 184 * t + 0.7) + 0.03 * math.sin(2 * math.pi * 276 * t + 1.9)
        out[i] += 0.010 * math.sin(2 * math.pi * 2150 * t) + 0.006 * math.sin(2 * math.pi * 3225 * t)
        out[i] += air[i] * (0.16 + 0.14 * math.cos(2 * math.pi * i / beat))
    for k in range(BEATS):
        strong = 1.0 if k % 2 == 0 else 0.86      # no two blades are the same
        start = round(k * beat)
        for j in range(int(beat)):
            t = j / RATE
            rise = min(1.0, t / 0.004)
            thump = math.sin(2 * math.pi * (52 * t + 1.6 * (1 - math.exp(-t / 0.018)))) * math.exp(-t / 0.028)
            at = (start + j) % N
            fade = min(1.0, (int(beat) - j) / 200)
            out[at] += strong * rise * fade * (0.95 * thump + 0.42 * slap[at] * math.exp(-t / 0.011))
    top = max(abs(v) for v in out)
    frames = b"".join(struct.pack("<h", round(v / top * PEAK * 32767)) for v in out)
    with wave.open(sys.argv[1], "wb") as w:
        w.setnchannels(1), w.setsampwidth(2), w.setframerate(RATE)
        w.writeframes(frames)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main()
