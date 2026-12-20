#!/usr/bin/env python3
"""XAZA PRECISION CLIP - reproducible measurements (aliasing, THD, IMD, loudness-matched curve comparison,
transparency, latency). Uses the offline renderer (clip_render) built from the same engine as the plugin.

Usage: python3 measure.py <clip_render> <signals_dir> <out_dir>
Results: CSV files + PNG plots in out_dir. Nothing here is hand-edited: TEST_REPORT.md quotes these files.
"""
import csv
import os
import subprocess
import sys
import tempfile

import numpy as np
from scipy.signal import butter, filtfilt, firwin, lfilter, resample_poly

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

RENDER, SIGDIR, OUT = sys.argv[1], sys.argv[2], sys.argv[3]
FS = 48000
CURVES = ["Hard", "Knee", "Cubic", "Tanh", "Sigmoid"]
os.makedirs(OUT, exist_ok=True)
TMP = tempfile.mkdtemp()


def render(x, fs=FS, **kw):
    src, dst = os.path.join(TMP, "in.f32"), os.path.join(TMP, "out.f32")
    np.asarray(x, dtype="<f4").tofile(src)
    args = [RENDER, src, dst, str(fs)] + [f"{k}={v}" for k, v in kw.items()]
    lat = int(subprocess.run(args, check=True, capture_output=True, text=True).stdout.strip())
    y = np.fromfile(dst, dtype="<f4").reshape(-1, 2).astype(float)
    return y, lat


def load(name, fs=FS):
    return np.fromfile(os.path.join(SIGDIR, f"{name}_{fs}.f32"), dtype="<f4").reshape(-1, 2).astype(float)


def tone(f, n, amp, fs=FS):
    x = amp * np.sin(2 * np.pi * f * np.arange(n) / fs)
    return np.stack([x, x], 1)


def kweight(x, fs):
    f0, G, Q = 1681.974450955533, 3.999843853973347, 0.7071752369554196
    K = np.tan(np.pi * f0 / fs); Vh = 10 ** (G / 20); Vb = Vh ** 0.4996667741545416
    a0 = 1 + K / Q + K * K
    b1 = [(Vh + Vb * K / Q + K * K) / a0, 2 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0]
    a1 = [1, 2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0]
    f0, Q = 38.13547087602444, 0.5003270373238773
    K = np.tan(np.pi * f0 / fs); a0 = 1 + K / Q + K * K
    return lfilter([1, -2, 1], [1, 2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0], lfilter(b1, a1, x, axis=0), axis=0)


def lufs(x, fs=FS):
    """BS.1770-4 gated integrated loudness (independent numpy implementation)."""
    y = kweight(x, fs)
    blk, hop = int(0.4 * fs), int(0.1 * fs)
    ms = np.array([np.sum(np.mean(y[i:i + blk] ** 2, axis=0)) for i in range(0, len(y) - blk + 1, hop)])
    lk = -0.691 + 10 * np.log10(ms + 1e-30)
    g = ms[lk > -70]
    if len(g) == 0:
        return -np.inf
    rel = -0.691 + 10 * np.log10(np.mean(g)) - 10
    return -0.691 + 10 * np.log10(np.mean(ms[(lk > -70) & (lk > rel)]))


# Reference reconstruction filter: 16x, 4097 taps (256 per phase), Kaiser beta 12, cutoff 0.975 Nyquist.
# scipy's default resample_poly filter (beta 5, 20 taps/phase) has passband ripple that over-reads transient
# peaks by up to ~0.25 dB; this one stays within 0.001 dB to 0.95 Nyquist (= the plugin's wet bandwidth).
TP_FIR = firwin(16 * 256 + 1, 0.975 / 16, window=("kaiser", 12.0))   # resample_poly applies the x16 gain


def true_peak_db(x, factor=16, edge=512):
    """Max of the 16x reconstruction, ignoring `edge` samples at both ends (filter start-up ringing)."""
    return 20 * np.log10(max(np.max(np.abs(resample_poly(x[:, c], factor, 1, window=TP_FIR)[edge * factor:-edge * factor])) for c in range(x.shape[1])) + 1e-30)


def spectrum_power(y):
    w = np.blackman(len(y))
    return np.abs(np.fft.rfft(y * w)) ** 2


def alias_db(y, k0):
    P = spectrum_power(y)
    k = np.arange(len(P))
    harm = np.zeros(len(P), bool)
    for h in range(1, len(P) // k0 + 2):
        harm |= np.abs(k - h * k0) <= 4
    harm[:3] = True
    return 10 * np.log10(P[~harm].sum() / P[1:].sum())


def harmonics(y, f, fs=FS, n_h=10):
    n = len(y)
    P = spectrum_power(y)
    def band(fr):
        k = int(round(fr * n / fs))
        return P[max(1, k - 3):k + 4].sum()
    h = [band(f * i) for i in range(1, n_h + 1) if f * i < fs / 2]
    return h


def write_csv(name, header, rows):
    with open(os.path.join(OUT, name), "w", newline="") as fh:
        w = csv.writer(fh)
        w.writerow(header)
        w.writerows(rows)


# ---------------------------------------------------------------- A. aliasing vs oversampling / ADAA
N = 16384
alias_rows = []
for k0 in (1024, 3072, 5120):                     # 3 kHz, 9 kHz, 15 kHz (bin centred)
    f = k0 * FS / N
    x = tone(f, 3 * N, 10 ** (-6 / 20))
    for os_i, fac in enumerate([1, 2, 4, 8, 16]):
        for adaa in (0, 1):
            if fac == 1 and adaa:
                continue
            y, _ = render(x, curve=0, input=12, ceiling=-1, os=os_i, adaa=adaa, guard=0)
            alias_rows.append([round(f, 1), fac, adaa, round(alias_db(y[N:2 * N, 0], k0), 1)])
write_csv("alias.csv", ["tone_hz", "oversampling", "adaa", "alias_db_rel_total"], alias_rows)

plt.figure(figsize=(8, 4))
for f in sorted({r[0] for r in alias_rows}):
    for adaa, ls in ((0, "--"), (1, "-")):
        pts = [(r[1], r[3]) for r in alias_rows if r[0] == f and (r[2] == adaa or r[1] == 1)]
        plt.semilogx([p[0] for p in pts], [p[1] for p in pts], ls, marker="o", base=2, label=f"{f/1000:.1f} kHz {'ADAA' if adaa else 'no ADAA'}")
plt.xlabel("oversampling factor"); plt.ylabel("alias power rel. total (dB)"); plt.grid(alpha=.3)
plt.title("Hard clip, +12 dB drive, -6 dBFS tone, 48 kHz"); plt.legend(fontsize=7, ncol=2); plt.tight_layout()
plt.savefig(os.path.join(OUT, "alias.png"), dpi=120); plt.close()

# ---------------------------------------------------------------- B. THD per curve vs drive
thd_rows = []
x = tone(1000, 3 * N, 10 ** (-6 / 20))
for ci, name in enumerate(CURVES):
    for drive in range(0, 19, 3):
        y, _ = render(x, curve=ci, input=drive, ceiling=-1, os=4, guard=0)
        h = harmonics(y[N:2 * N, 0], 1000)
        thd = 10 * np.log10(sum(h[1:]) / h[0])
        thd_rows.append([name, drive, round(thd, 1), round(10 * np.log10(h[1] / h[0] + 1e-30), 1), round(10 * np.log10(h[2] / h[0] + 1e-30), 1)])
write_csv("thd.csv", ["curve", "drive_db", "thd_db", "h2_dbc", "h3_dbc"], thd_rows)
plt.figure(figsize=(7, 4))
for name in CURVES:
    pts = [(r[1], r[2]) for r in thd_rows if r[0] == name]
    plt.plot([p[0] for p in pts], [p[1] for p in pts], marker="o", label=name)
plt.xlabel("drive (dB) into -1 dBFS ceiling, -6 dBFS 1 kHz sine"); plt.ylabel("THD (dB)"); plt.grid(alpha=.3); plt.legend()
plt.tight_layout(); plt.savefig(os.path.join(OUT, "thd.png"), dpi=120); plt.close()

# ---------------------------------------------------------------- C. IMD (SMPTE 60 Hz + 7 kHz, 4:1) per curve
imd_rows = []
smpte = load("smpte_imd")
for ci, name in enumerate(CURVES):
    y, _ = render(smpte, curve=ci, input=6, ceiling=-1, os=4, guard=0)
    seg = y[FS:FS + N, 0]
    P = spectrum_power(seg)
    def band(fr):
        k = int(round(fr * N / FS)); return P[k - 3:k + 4].sum()
    side = sum(band(7000 + s * 60 * m) for m in (1, 2, 3) for s in (-1, 1))
    imd_rows.append([name, round(10 * np.log10(side / band(7000)), 1)])
write_csv("imd_smpte.csv", ["curve", "imd_db"], imd_rows)

# ---------------------------------------------------------------- D. loudness-matched comparison (methodology after Slatin:
# every curve is driven to the same integrated loudness at the same -1 dBTP ceiling, then compared)
music = load("music_like")
ref_l = lufs(music)
target = -9.0
cmp_rows = []
for ci, name in enumerate(CURVES):
    lo, hi = 0.0, 24.0
    for _ in range(12):                              # bisection on drive
        mid = 0.5 * (lo + hi)
        y, lat = render(music, curve=ci, input=mid, ceiling=-1, os=4, guard=1)
        if lufs(y) < target: lo = mid
        else: hi = mid
    y, lat = render(music, curve=ci, input=hi, ceiling=-1, os=4, guard=1)
    yl = y[lat:]
    xl = music[:len(yl)]
    g = 10 ** ((lufs(yl) - ref_l) / 20)              # loudness-matched linear reference
    resid = yl - g * xl
    res_db = 10 * np.log10(np.sum(resid ** 2) / np.sum(yl ** 2))
    crest = 20 * np.log10(np.max(np.abs(yl)) / np.sqrt(np.mean(yl ** 2)))
    cmp_rows.append([name, round(hi, 2), round(lufs(yl), 2), round(true_peak_db(yl), 2), round(crest, 2), round(res_db, 1)])
write_csv("loudness_matched_curves.csv", ["curve", "drive_db_for_-9_LUFS", "lufs", "true_peak_dbtp", "crest_db", "residual_db_vs_linear"], cmp_rows)

# ---------------------------------------------------------------- E. transparency, latency, delta identity, true peak per signal
tr_rows = []
for name in ("music_like", "pink_noise", "sweep_exp", "multitone"):
    x = load(name)
    peak = np.max(np.abs(x))
    y, lat = render(x, curve=1, knee=0.25, input=0, ceiling=0, os=3)
    e = y[lat:] - x[:len(y) - lat]
    ref = x[FS:len(y) - lat]
    full = 10 * np.log10(np.sum(e[FS:] ** 2) / np.sum(ref ** 2) + 1e-30)
    b, a = butter(8, 20000, fs=FS)                      # audible band only (the wet path is band-limited above 0.95 Nyquist)
    eb = filtfilt(b, a, e, axis=0)[FS:]
    band = 10 * np.log10(np.sum(eb ** 2) / np.sum(filtfilt(b, a, x, axis=0)[FS:len(y) - lat] ** 2) + 1e-30)
    tr_rows.append([name, lat, round(20 * np.log10(peak), 2), round(full, 1), round(band, 1)])
write_csv("transparency.csv", ["signal", "latency_samples", "input_peak_dbfs", "null_residual_full_band_db", "null_residual_20k_band_db"], tr_rows)

tp_rows = []
for name in ("music_like", "pink_noise", "white_noise", "square_1k", "tone_bursts", "multitone"):
    x = load(name)
    for drive in (6, 12, 18):
        y, lat = render(x, curve=0, input=drive, ceiling=-1, os=4, guard=1)
        tp_rows.append([name, drive, round(true_peak_db(y[lat + 2000:]), 3)])
write_csv("true_peak.csv", ["signal", "drive_db", "true_peak_dbtp_16x"], tp_rows)

# ---------------------------------------------------------------- transfer curves figure
plt.figure(figsize=(5, 5))
xs = np.linspace(-2, 2, 801)
for ci, name in enumerate(CURVES):
    x = np.stack([xs, xs], 1)
    # static curve straight from the engine is not exposed by the renderer; draw from the closed forms
    def f(v):
        a = np.abs(v); s = np.sign(v)
        if name == "Hard": return np.clip(v, -1, 1)
        if name == "Knee":
            k = 0.25; c = 1 - k; d = a - c
            return np.where(a <= c, v, np.where(a >= 1 + k, s, s * (a - d * d / (4 * k))))
        if name == "Cubic": return np.where(a >= 1.5, s, v - 4 / 27 * v ** 3)
        if name == "Tanh": return np.tanh(v)
        return v / np.sqrt(1 + v * v)
    plt.plot(xs, f(xs), label=name)
plt.grid(alpha=.3); plt.legend(); plt.xlabel("input / ceiling"); plt.ylabel("output / ceiling"); plt.title("Curves (normalised)")
plt.tight_layout(); plt.savefig(os.path.join(OUT, "curves.png"), dpi=120); plt.close()

print("written:", sorted(os.listdir(OUT)))
