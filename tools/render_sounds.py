#!/usr/bin/env python3
"""Rebuild the original ZPEFM cues with the Python standard library."""

import sys
import wave
from array import array
from math import cos, exp, sin, sqrt, tanh, tau
from pathlib import Path
from random import Random

RATE = 48000
FULL_CHARGE = 1.600
ASSETS = Path(__file__).resolve().parents[1] / "assets"


def rise(t, seconds):
    return 0.5 - 0.5 * cos(tau * 0.5 * min(1, max(0, t / seconds)))


def sweep(t, start, end, decay):
    """Phase of a pitch settling exponentially from start to end in Hz."""
    return tau * (end * t + (start - end) * decay * (1 - exp(-t / decay)))


def air(seed):
    """Band-pass noise with a movable center and constant resonance."""
    rng = Random(seed)
    low = band = 0.0

    def sample(hz):
        nonlocal low, band
        step = 2 * sin(0.5 * tau * hz / RATE)
        low += step * band
        band += step * (rng.uniform(-1, 1) - low - 0.72 * band)
        return band / sqrt(step)

    return sample


def latch(t, hiss):
    if t < 0:
        return 0
    click = 0.6 * hiss * exp(-t / 0.006)
    body = sin(sweep(t, 340, 96, 0.009)) * exp(-t / 0.045)
    ring = (sin(tau * 886 * t) + 0.53 * sin(tau * 2107 * t)) * exp(-t / 0.034)
    return rise(t, 0.0007) * (click + 0.57 * body + 0.17 * ring)


def grab(t, wind, spark):
    # A rising field, a brief pressure dip, then two mechanical contacts.
    u = min(t / 0.245, 1)
    phase = tau * (112 * t + 182 * t * u * 0.5 + 91 * max(0, t - 0.245))
    field = sin(phase + 0.7 * sin(phase * 2.01)) + 0.41 * sin(phase * 1.503)
    suction = wind(380 + 1750 * u * u)
    hiss = spark(4900)
    sound = rise(t, 0.018) * rise(0.251 - t, 0.032) * (
        0.23 * field + (0.1 + 0.3 * u ** 3) * suction)
    lock = t - 0.244
    sound += latch(lock, hiss) + 0.31 * latch(lock - 0.032, hiss)
    if lock > 0:
        chord = sin(tau * 147 * lock) + 0.52 * sin(tau * 441 * lock)
        sound += 0.24 * chord * rise(lock, 0.013) * exp(-lock / 0.125)
    return sound


def launch(t, wind, spark):
    # A short ion crack leads the pressure wave. Two detuned coils ring out.
    hiss = spark(6200 - 4800 * rise(t, 0.15))
    blast = wind(260 + 1350 * exp(-t / 0.038))
    arc = sweep(t, 3400, 170, 0.021)
    crack = (0.75 * hiss + 0.42 * sin(arc + 2.2 * sin(1.43 * arc))) * exp(-t / 0.018)
    sound = crack + 0.77 * blast * exp(-t / 0.145)
    sound += 0.15 * hiss * exp(-t / 0.095) * (1 + sin(tau * 79 * t))
    punch = t - 0.004
    if punch > 0:
        phase = sweep(punch, 198, 52, 0.029)
        bass = sin(phase) + 0.44 * sin(phase * 2) + 0.19 * sin(phase * 3)
        sound += 1.1 * bass * rise(punch, 0.003) * exp(-punch / 0.175)
    tail = sweep(t, 912, 147, 0.112)
    ring = sin(tail + 0.5 * sin(3 * tail)) + sin(1.015 * tail)
    return sound + 0.27 * ring * rise(t, 0.015) * exp(-t / 0.196)


def drop(t, wind, spark):
    hiss = spark(3700)
    phase = sweep(t, 294, 74, 0.098)
    decay = rise(t, 0.008) * exp(-t / 0.098)
    field = 0.31 * sin(phase) + 0.13 * sin(1.5 * phase)
    vent = 0.21 * wind(540 + 1650 * exp(-t / 0.059))
    return (field + vent) * decay + 0.39 * latch(t, hiss) + 0.17 * latch(t - 0.094, hiss)


def charge(t, wind, spark):
    # Two octaves up from the grab chord. The pulse rate rises with the pitch.
    u = min(1, t / FULL_CHARGE)
    phase = tau * t * (147 + 73.5 * u + 98 * u * u)
    field = sin(phase + (0.18 + 0.35 * u) * sin(phase * 2.01))
    field += 0.32 * sin(1.5 * phase) + 0.23 * sin(0.5 * phase)
    pulse = 0.86 + 0.14 * sin(tau * t * (3 + 5 * u))
    pressure = 0.19 * wind(460 + 1950 * u * u)
    age = t - FULL_CHARGE
    gain = rise(t, 0.235) * (0.08 + 0.26 * u) * rise(-age, 0.026)
    sound = gain * (field * pulse + pressure)
    if age >= 0:
        # A single mechanical lock and bright fifth mark the exact threshold.
        chime = sin(tau * 588 * age) + 0.65 * sin(tau * 882 * age)
        sound += 0.79 * latch(age, spark(4900))
        sound += 0.33 * chime * rise(age, 0.002) * exp(-age / 0.064)
    return sound


def mode(t, wind, spark, first, second):
    # A quiet contact, then two short, overlapping notes in the charge chord.
    def note(age, hz):
        if age <= 0:
            return 0
        phase = tau * hz * age
        tone = sin(phase) + 0.21 * sin(2 * phase) + 0.08 * sin(3 * phase)
        return tone * rise(age, 0.003) * exp(-age / 0.046)

    contact = 0.17 * spark(3800) * exp(-t / 0.006)
    return contact + 0.57 * note(t, first) + 0.66 * note(t - 0.062, second)


def mode_up(t, wind, spark):
    return mode(t, wind, spark, 588, 882)


def mode_down(t, wind, spark):
    return mode(t, wind, spark, 882, 588)


def pulse(t, wind, spark):
    # Time the pressure pop to the initial 90 ms of field buildup.
    p = max(0, t - 0.09)
    tone = sin(tau * (43 * p + 7.5 * (1 - exp(-24 * p))))
    sweep_in = 0.17 * sin(tau * (98 * t + 550 * t * t)) * max(0, 1 - abs(t - 0.064) / 0.055)
    envelope = rise(p, 0.004)
    blast = 0.84 * tone * exp(-6 * p) + 0.32 * spark(2700) * exp(-8 * p)
    wake = 0.22 * wind(450) * exp(-1.8 * p) * (1 + 0.25 * sin(21 * p))
    return sweep_in + envelope * (blast + wake)


def render(cue, duration, peak, seed):
    wind, spark = air(seed), air(seed + 1)
    dry = [tanh(cue(i / RATE, wind, spark)) for i in range(round(duration * RATE))]
    # Dim, irregular early reflections. Roll off subsonic energy before scaling.
    taps = [(round(RATE * delay), gain) for delay, gain in
            [(0.019, 0.13), (0.043, -0.10), (0.078, 0.07), (0.117, 0.05)]]
    samples = []
    low = 0.0
    for i, sample in enumerate(dry):
        sample += sum(dry[i - delay] * gain for delay, gain in taps if i >= delay)
        low += 0.003 * (sample - low)
        fade = rise(i / RATE, 0.0009) * rise((len(dry) - i - 1) / RATE, 0.048)
        samples.append((sample - low) * fade)
    scale = peak * 32767 / max(map(abs, samples))
    pcm = array("h", (round(scale * sample) for sample in samples))
    if sys.byteorder != "little":
        pcm.byteswap()
    with wave.open(str(ASSETS / f"{cue.__name__}.wav"), "wb") as target:
        target.setparams((1, 2, RATE, 0, "NONE", "not compressed"))
        target.writeframes(pcm.tobytes())


if __name__ == "__main__":
    ASSETS.mkdir(parents=True, exist_ok=True)
    render(grab, 0.72, 0.49, 42)
    render(launch, 1.08, 0.69, 44)
    render(drop, 0.49, 0.33, 46)
    render(charge, FULL_CHARGE + 0.250, 0.45, 48)
    render(pulse, 1.32, 0.70, 50)
    render(mode_up, 0.235, 0.36, 52)
    render(mode_down, 0.235, 0.36, 54)
