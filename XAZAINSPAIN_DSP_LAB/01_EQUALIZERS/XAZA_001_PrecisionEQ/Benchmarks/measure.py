#!/usr/bin/env python3
"""Response plots and error table for XAZA Precision EQ.
usage: measure.py <eq_response binary> <out dir>
Compares, per band setting: the processed (matched) digital response, the analog prototype
(same band at 48 x fs) and the RBJ bilinear design that most digital EQs start from."""
import csv, io, subprocess, sys
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

exe, out = sys.argv[1], sys.argv[2]
cases = [  # label, type, freq, gain, q, slope
    ("Bell +12 dB Q1 @ 10 kHz", 0, 10000, 12, 1.0, 1),
    ("Bell +12 dB Q1 @ 16 kHz", 0, 16000, 12, 1.0, 1),
    ("Bell -9 dB Q4 @ 12 kHz", 0, 12000, -9, 4.0, 1),
    ("High shelf +6 dB @ 8 kHz", 2, 8000, 6, 0.707, 1),
    ("High shelf -6 dB @ 16 kHz", 2, 16000, -6, 0.707, 1),
    ("Low shelf +6 dB @ 100 Hz", 1, 100, 6, 0.707, 1),
]
rows = []
fig, axes = plt.subplots(2, 3, figsize=(15, 8))
for fs in (44100, 48000):
    for (label, t, f, g, q, s), ax in zip(cases, axes.flat):
        txt = subprocess.run([exe, str(t), str(f), str(g), str(q), str(s), str(fs)], capture_output=True, text=True, check=True).stdout
        d = np.genfromtxt(io.StringIO(txt), delimiter=",", names=True)
        band = (d["hz"] >= 20) & (d["hz"] <= 20000)
        em = np.max(np.abs(d["xaza_db"][band] - d["analog_db"][band]))
        eb = np.max(np.abs(d["bilinear_db"][band] - d["analog_db"][band]))
        rows.append((label, fs, round(em, 3), round(eb, 3)))
        if fs == 48000:
            ax.semilogx(d["hz"], d["analog_db"], "k--", lw=1, label="analog prototype")
            ax.semilogx(d["hz"], d["bilinear_db"], color="#e0b341", lw=1.2, label=f"bilinear (max err {eb:.2f} dB)")
            ax.semilogx(d["hz"], d["xaza_db"], color="#1d9a5b", lw=1.6, label=f"XAZA matched (max err {em:.2f} dB)")
            ax.set_title(f"{label}, 48 kHz", fontsize=10); ax.set_xlim(20, 24000); ax.grid(alpha=0.3); ax.legend(fontsize=8)
            ax.set_xlabel("Hz"); ax.set_ylabel("dB")
fig.tight_layout(); fig.savefig(f"{out}/response_vs_analog.png", dpi=110)
with open(f"{out}/response_error.csv", "w", newline="") as fh:
    w = csv.writer(fh); w.writerow(["case", "sample_rate", "xaza_max_err_db", "bilinear_max_err_db"]); w.writerows(rows)
for r in rows: print(r)
