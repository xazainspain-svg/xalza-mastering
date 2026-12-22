#!/usr/bin/env python3
"""Fails if two DSP Lab plug-ins share a PLUGIN_CODE (hosts derive the plug-in ID from it)."""
import pathlib, re, sys
root = pathlib.Path(__file__).resolve().parents[1]
codes = {}
for cm in sorted(root.glob("*/XAZA_*/CMakeLists.txt")):
    m = re.search(r"PLUGIN_CODE\s+(\S{4})", cm.read_text())
    if m: codes.setdefault(m.group(1), []).append(cm.parent.name)
dup = {c: p for c, p in codes.items() if len(p) > 1}
for c, p in dup.items(): print(f"duplicate PLUGIN_CODE {c}: {', '.join(p)}")
print(f"{len(codes)} plug-ins, {len(dup)} duplicate codes")
sys.exit(1 if dup else 0)
