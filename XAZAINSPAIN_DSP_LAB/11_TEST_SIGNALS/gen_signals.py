#!/usr/bin/env python3
"""XAZAINSPAIN DSP LAB - reference test signals (deterministic, seed fixed).

Usage: python3 gen_signals.py [out_dir] [sample_rate]
Writes 32-bit float stereo WAV files plus raw interleaved .f32 twins (for the offline renderers).
Every signal is synthetic: no third-party audio is used or required.
"""
import os
import sys

import numpy as np
from scipy.io import wavfile
from scipy.signal import lfilter

RNG = np.random.default_rng(20261220)


def db(x):
    return 10 ** (x / 20)


def stereo(x, y=None):
    return np.stack([x, x if y is None else y], 1).astype(np.float32)


def pink(n):
    # Paul Kellet's refined filter on white noise, normalised to unit RMS
    w = RNG.normal(size=n)
    b = [0.049922035, -0.095993537, 0.050612699, -0.004408786]
    a = [1, -2.494956002, 2.017265875, -0.522189400]
    p = lfilter(b, a, w)
    return p / np.sqrt(np.mean(p ** 2))


def music_like(fs, seconds=12.0):
    """Synthetic mix with a realistic crest factor: kick, snare, hats, sub bass, chords. 120 BPM."""
    n = int(fs * seconds)
    t = np.arange(n) / fs
    out = np.zeros((n, 2))
    beat = int(fs * 0.5)
    for k in range(0, n, beat):  # kick on every beat
        m = min(n - k, int(fs * 0.4))
        tt = np.arange(m) / fs
        f = 50 + 120 * np.exp(-tt * 30)
        kick = np.sin(2 * np.pi * np.cumsum(f) / fs) * np.exp(-tt * 9)
        out[k:k + m] += 0.9 * kick[:, None]
    for k in range(beat, n, 2 * beat):  # snare on 2 and 4
        m = min(n - k, int(fs * 0.25))
        tt = np.arange(m) / fs
        sn = (RNG.normal(size=m) * 0.5 + np.sin(2 * np.pi * 190 * tt)) * np.exp(-tt * 18)
        out[k:k + m, 0] += 0.55 * sn
        out[k:k + m, 1] += 0.5 * sn
    for k in range(0, n, beat // 2):  # hats on eighths
        m = min(n - k, int(fs * 0.05))
        hh = np.diff(RNG.normal(size=m + 1)) * np.exp(-np.arange(m) / fs * 80)
        out[k:k + m, 0] += 0.12 * hh
        out[k:k + m, 1] += 0.15 * hh
    roots = [41.2, 41.2, 55.0, 49.0]  # E1 E1 A1 G1, one per bar
    bar = 4 * beat
    for i, k in enumerate(range(0, n, bar)):
        m = min(n - k, bar)
        tt = np.arange(m) / fs
        f0 = roots[i % 4]
        bass = np.tanh(1.5 * np.sin(2 * np.pi * f0 * tt)) * 0.45
        chord = sum(np.sin(2 * np.pi * f0 * 4 * r * tt + ph) for r, ph in [(1, 0), (1.26, 1), (1.5, 2)]) * 0.06
        out[k:k + m, 0] += bass + chord
        out[k:k + m, 1] += bass + 0.9 * chord
    out *= db(-6) / np.max(np.abs(out))
    return out.astype(np.float32)


def signals(fs):
    s = {}
    n = int(fs * 4)
    t = np.arange(n) / fs
    imp = np.zeros(n); imp[1000] = 0.5
    s["impulse"] = stereo(imp)
    T, f1, f2 = 4.0, 20.0, fs / 2 * 0.95  # exponential sweep (Farina)
    L = T / np.log(f2 / f1)
    s["sweep_exp"] = stereo(db(-6) * np.sin(2 * np.pi * f1 * L * (np.exp(t / L) - 1)))
    s["white_noise"] = stereo(db(-12) * RNG.uniform(-1, 1, n))
    s["pink_noise"] = stereo(db(-18) * pink(n), db(-18) * pink(n))
    freqs = np.geomspace(31.5, 16000, 31)
    mt = sum(np.sin(2 * np.pi * f * t + RNG.uniform(0, 2 * np.pi)) for f in freqs)
    s["multitone"] = stereo(db(-6) * mt / np.max(np.abs(mt)))
    s["square_1k"] = stereo(db(-12) * np.sign(np.sin(2 * np.pi * 1000.5 * t)))
    s["triangle_1k"] = stereo(db(-6) * (2 / np.pi) * np.arcsin(np.sin(2 * np.pi * 1000 * t)))
    s["sine_1k_-6"] = stereo(db(-6) * np.sin(2 * np.pi * 1000 * t))
    s["smpte_imd"] = stereo(db(-6) * (0.8 * np.sin(2 * np.pi * 60 * t) + 0.2 * np.sin(2 * np.pi * 7000 * t)))
    s["ccif_imd"] = stereo(db(-6) * 0.5 * (np.sin(2 * np.pi * 19000 * t) + np.sin(2 * np.pi * 20000 * t)))
    burst = np.zeros(n)
    for k in range(0, n, int(fs * 0.5)):
        m = int(fs * 0.01)
        burst[k:k + m] = np.sin(2 * np.pi * 2000 * np.arange(m) / fs)
    s["tone_bursts"] = stereo(db(-3) * burst)
    a, b = pink(n), pink(n)
    s["stereo_correlated"] = stereo(db(-18) * a, db(-18) * a)
    s["stereo_decorrelated"] = stereo(db(-18) * a, db(-18) * b)
    s["music_like"] = music_like(fs)
    return s


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "/tmp/xaza-signals"
    fs = int(sys.argv[2]) if len(sys.argv) > 2 else 48000
    os.makedirs(out, exist_ok=True)
    sigs = signals(fs)
    for name, x in sigs.items():
        wavfile.write(os.path.join(out, f"{name}_{fs}.wav"), fs, x)
        x.astype("<f4").tofile(os.path.join(out, f"{name}_{fs}.f32"))
    print(f"{len(sigs)} signals written to {out}")


if __name__ == "__main__":
    main()
