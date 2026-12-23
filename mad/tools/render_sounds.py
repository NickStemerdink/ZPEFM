#!/usr/bin/env python3
"""Synthesize the original MAD cues using only the standard library."""

import sys
import wave
from array import array
from math import cos, exp, sin, tanh, tau
from pathlib import Path
from random import Random

RATE = 48_000
ASSETS = Path(__file__).resolve().parents[1] / "assets"


def rise(t, duration):
    return 0.5 - 0.5 * cos(0.5 * tau * min(1.0, max(0.0, t / duration)))


def bend(t, start, end, decay):
    """Integrate an exponentially settling pitch into a continuous phase."""
    return tau * (end * t + (start - end) * decay * (1 - exp(-t / decay)))


def snap(t, pitch, noise):
    if t < 0:
        return 0.0
    # A short metal contact excites the housing and two inharmonic modes.
    click = 0.46 * noise * exp(-t / 0.0038)
    shell = 0.51 * sin(bend(t, 480, 168, 0.004)) * exp(-t / 0.019)
    steel = 0.20 * sin(tau * pitch * 2.71 * t) * exp(-t / 0.021)
    steel += 0.13 * sin(tau * pitch * 4.26 * t) * exp(-t / 0.008)
    return rise(t, 0.00055) * (click + shell + steel)


def lock(t, pitch):
    if t < 0:
        return 0.0
    phase = bend(t, pitch * 0.72, pitch, 0.009)
    tone = sin(phase + 0.28 * sin(phase * 2.01)) + 0.37 * sin(phase * 1.5)
    return rise(t, 0.004) * exp(-t / 0.055) * tone


def pin(t, noise):
    return snap(t, 523, noise) + 0.43 * lock(t - 0.005, 523)


def link(t, noise):
    # The second pawl closes a fifth above the pin, with a deeper body.
    u = t - 0.061
    first = 0.70 * snap(t, 659, noise) + 0.25 * lock(t, 659)
    second = snap(u, 784, noise) + 0.50 * lock(u, 784) + 0.36 * lock(u, 196)
    return first + second


def cut(t, noise):
    # The cable loses tension while the spool runs down.
    phase = bend(t, 904, 164, 0.047)
    twang = sin(phase + 0.62 * sin(phase * 2.04)) + 0.39 * sin(phase * 1.008)
    teeth = noise * (0.12 + 0.10 * cos(phase / 8))
    return 0.72 * snap(t, 587, noise) + rise(t, 0.002) * exp(-t / 0.065) * (0.40 * twang + teeth)


def rebound(t, noise, pitch, tension, sustain):
    # A short low thump under the pluck. The pitch rises rapidly with
    # tension, then settles with a little wobble as the cable rings out.
    hit = 0.58 * sin(bend(t, 245, 68, 0.011)) * exp(-t / 0.034)
    hit += 0.38 * noise * exp(-t / 0.005)
    phase = bend(t, pitch + tension, pitch, 0.065)
    phase -= tau * tension * 0.008 * (1 - exp(-t / 0.008))
    phase += 0.72 * sin(tau * 14 * t) * exp(-t / 0.12)

    # Slightly stretched overtones fade before the fundamental.
    cord = 0.65 * sin(phase) + 0.21 * sin(phase * 1.014)
    cord += 0.39 * sin(phase * 2.019) * exp(-t / 0.10)
    cord += 0.24 * sin(phase * 3.072) * exp(-t / 0.055)
    cord += 0.15 * sin(phase * 5.19) * exp(-t / 0.031)
    return rise(t, 0.0007) * hit + rise(t, 0.003) * exp(-t / sustain) * cord


def twang(t, noise):
    return rebound(t, noise, 147, 245, 0.091)


def twang_hard(t, noise):
    return rebound(t, noise, 196, 434, 0.116)


def render(cue, milliseconds, peak, seed):
    rng = Random(seed)
    fast = slow = dc = 0.0
    samples = []
    count = RATE * milliseconds // 1000
    for i in range(count):
        # Band-limit the metal texture, then remove low-frequency drift.
        fast += 0.62 * (rng.uniform(-1, 1) - fast)
        slow += 0.18 * (fast - slow)
        sample = tanh(cue(i / RATE, 2 * (fast - slow)))
        dc += 0.003 * (sample - dc)
        samples.append((sample - dc) * rise((count - 1 - i) / RATE, 0.031))

    scale = peak * 32767 / max(map(abs, samples))
    pcm = array("h", (round(scale * sample) for sample in samples))
    if sys.byteorder != "little":
        pcm.byteswap()
    with wave.open(str(ASSETS / f"{cue.__name__}.wav"), "wb") as target:
        target.setparams((1, 2, RATE, 0, "NONE", "not compressed"))
        target.writeframes(pcm.tobytes())


if __name__ == "__main__":
    ASSETS.mkdir(exist_ok=True)
    render(pin, 230, 0.37, 311)
    render(link, 310, 0.43, 317)
    render(cut, 250, 0.38, 331)
    render(twang, 390, 0.40, 337)
    render(twang_hard, 480, 0.52, 347)
