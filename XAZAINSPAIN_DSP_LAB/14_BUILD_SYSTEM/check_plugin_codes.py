#!/usr/bin/env python3
"""Fails if two DSP Lab plug-ins share a PLUGIN_CODE (hosts derive the plug-in ID from it) or a BUNDLE_ID
(macOS identifies bundles by it)."""
import pathlib, re, sys
root = pathlib.Path(__file__).resolve().parents[1]
codes, bundles = {}, {}
for cm in sorted(root.glob("*/XAZA_*/CMakeLists.txt")):
    s = cm.read_text()
    m = re.search(r"PLUGIN_CODE\s+(\S{4})", s)
    if m: codes.setdefault(m.group(1), []).append(cm.parent.name)
    b = re.search(r"BUNDLE_ID\s+(\S+)", s)
    if b: bundles.setdefault(b.group(1), []).append(cm.parent.name)
dup = {c: p for c, p in codes.items() if len(p) > 1}
dupb = {c: p for c, p in bundles.items() if len(p) > 1}
for c, p in dup.items(): print(f"duplicate PLUGIN_CODE {c}: {', '.join(p)}")
for c, p in dupb.items(): print(f"duplicate BUNDLE_ID {c}: {', '.join(p)}")
print(f"{len(codes)} plug-ins, {len(dup)} duplicate codes, {len(dupb)} duplicate bundle ids")
sys.exit(1 if dup or dupb else 0)
