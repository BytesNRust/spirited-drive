#!/usr/bin/env python3
"""Make the police radio's lines (data/sounds/radio_*.wav): a Piper voice through a radio filter.

Needs piper-tts and numpy, and the voice's .onnx with its .onnx.json (see data/sounds/LICENSES.md):
    gen_radio_voice.py en_US-norman-medium.onnx data/sounds
"""
import sys
import wave
from pathlib import Path

import numpy as np

RATE = 22050
LINES = {
    "comment": ["Suspect is still running.", "Still behind the suspect.", "Suspect is not slowing down.",
                "Keep the pressure on.", "I have the suspect in sight.", "Suspect is all over the road."],
    "chase": ["I have a speeder. Going after it.", "Dispatch, I am in pursuit.", "Suspect will not stop. In pursuit."],
    "backup": ["Requesting backup.", "Another unit is on its way.", "All units, assist in the pursuit."],
    "helicopter": ["The helicopter is overhead.", "Helicopter has the suspect."],
    "roadblock": ["Roadblock is set up ahead.", "The road ahead is blocked."],
    "spikes": ["Spike strip is down.", "Spikes are on the road."],
    "flat": ["Suspect has a flat tire.", "The spikes got the tires."],
    "lost": ["We lost the suspect.", "Suspect is gone. Calling it off."],
    "ticket": ["Suspect has stopped. Writing a ticket.", "Vehicle stopped."],
    "arrest": ["Suspect is in custody.", "We have the driver. Pursuit is over."],
}


def band(x, low=350.0, high=3400.0):
    """What a radio lets through, its edges soft."""
    f = np.fft.rfftfreq(len(x), 1 / RATE)
    gain = 1 / np.sqrt(1 + (low / np.maximum(f, 1)) ** 8) / np.sqrt(1 + (f / high) ** 12)
    return np.fft.irfft(np.fft.rfft(x) * gain, len(x))


def radio(voice, noise):
    loud = np.abs(voice) > 0.02 * np.abs(voice).max()
    first, last = np.flatnonzero(loud)[[0, -1]]
    voice = voice[first:last + 1]
    lead, tail = int(0.10 * RATE), int(0.16 * RATE)
    x = np.concatenate([np.zeros(lead), voice, np.zeros(tail)])
    x = band(np.concatenate([x, np.zeros(RATE // 4)]))[:len(x)]
    x = np.tanh(2.0 * x / np.abs(x).max())                      # the transmitter's limiter
    hiss = band(noise.standard_normal(len(x) + RATE))[:len(x)]
    x += 0.022 * hiss / hiss.std()
    for at, length, level in ((0, 0.02, 0.5), (len(x) - tail // 2, 0.07, 0.35)):   # the key pressed, the squelch as it is let go
        n = int(length * RATE)
        burst = band(noise.standard_normal(n + RATE))[:n]
        x[at:at + n] += level * burst / np.abs(burst).max() * np.linspace(1, 0, n)
    x = band(np.concatenate([x, np.zeros(RATE // 4)]))[:len(x)]
    fade = int(0.004 * RATE)
    x[:fade] *= np.linspace(0, 1, fade)
    x[-fade:] *= np.linspace(1, 0, fade)
    return 0.89 * np.tanh(x * 10 ** (-10 / 20) / x.std())       # loud: it is heard over an engine


def main():
    from piper_tts import PiperVoice, SynthesisConfig
    voice = PiperVoice.load(sys.argv[1])
    out = Path(sys.argv[2])
    noise = np.random.default_rng(1996)
    how = SynthesisConfig(length_scale=1.0, noise_scale=0.5, noise_w_scale=0.6)
    assert voice.config.sample_rate == RATE
    for kind, texts in LINES.items():
        for i, text in enumerate(texts, 1):
            said = np.concatenate([c.audio_float_array for c in voice.synthesize(text, how)]).astype(float)
            x = radio(said, noise)
            with wave.open(str(out / f"radio_{kind}_{i}.wav"), "wb") as w:
                w.setnchannels(1), w.setsampwidth(2), w.setframerate(RATE)
                w.writeframes((x * 32767).astype("<i2").tobytes())
            print(f"radio_{kind}_{i}.wav {len(x) / RATE:.2f} s  {text}")


if __name__ == "__main__":
    main()
