#!/usr/bin/env python3
"""Unit tests for the mixing guide and the diagnosis heuristics (no plugin needed)."""
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import xaza_mcp as x  # noqa: E402

failures = 0


def check(ok, what):
    global failures
    print(("PASS  " if ok else "FAIL  ") + what)
    failures += 0 if ok else 1


def spectrum(tilt=-4.0, bumps=None, side_low=-30.0, corr=0.5, crest=11.0, peak=-6.0):
    bands = []
    for k in range(-17, 14):
        hz = round(1000 * 2 ** (k / 3), 1)
        db = -20 + tilt * math.log2(hz / 1000)
        for centre, gain in (bumps or {}).items():
            if abs(math.log2(hz / centre)) < 0.17:
                db += gain
        side = db + (side_low if hz < 120 else -12)
        bands.append({"hz": hz, "db": db, "mid_db": db, "side_db": side})
    return {"bands": bands, "correlation": corr, "crest_db": crest, "peak_dbfs": peak, "stale": False}


def issues(spec, role="mix", meters=None):
    return [f["issue"] for f in x.diagnose_spectrum(spec, meters or {"lufs_short_term": -16}, role)]


check(issues(spectrum()) == ["no clear problem measured"], "balanced mix: no false alarms")
r = issues(spectrum(bumps={315: 7}))
check(any("320 Hz" in i for i in r) and "muddy low-mids" in r, "bump at 315 Hz: resonance + mud")
check(any("3170 Hz (presence" in i for i in issues(spectrum(bumps={3150: 6}))), "narrow bump at 3.15 kHz: resonance")
check("harsh upper mids" in issues(spectrum(bumps={2500: 3, 3150: 3, 4000: 3})), "broad 2.5-4 kHz excess: harshness")
check("bright / thin overall balance" in issues(spectrum(tilt=0.0)), "flat tilt flagged bright")
check("dark / heavy overall balance" in issues(spectrum(tilt=-9.0)), "steep tilt flagged dark")
check("stereo low end" in issues(spectrum(side_low=-3)), "wide low end flagged")
check("phase problem" in issues(spectrum(corr=-0.3)), "negative correlation flagged")
check("over-compressed / dense" in issues(spectrum(crest=6.0)), "low crest flagged")
check("little headroom for mastering" in issues(spectrum(peak=-0.5)), "hot peaks flagged")
check(issues(spectrum(tilt=0.0, peak=-0.5, crest=6), role="track") == ["no clear problem measured"],
      "track role skips mix-only checks")
check(issues({"bands": [], "stale": True}) == ["no audio"], "stale audio reported")

topics = x.guide_topics()
check(len(topics) == 14 and "compression" in topics, f"guide topics ({len(topics)})")
check("Mixing workflow" in x.guide("workflow") and "CS1" in x.guide("xaza_plugins"), "guide text")
check(all(t in x.guide("all") for t in ("# EQ", "# Compression", "# Low end")), "guide all")
try:
    x.guide("cooking")
    check(False, "unknown topic refused")
except x.LinkError:
    check(True, "unknown topic refused")
p = x.get_prompt("mix_for_me", {"genre": "reggaeton"})["messages"][0]["content"]["text"]
check("reggaeton" in p and "not specified" in p, "mix_for_me prompt with optional arguments")

print(("\nALL PASSED" if failures == 0 else "\nFAILED") + f" ({failures} failures)")
sys.exit(1 if failures else 0)
