#!/usr/bin/env python3
"""XAZAINSPAIN DSP LAB - release packaging.

  python3 package.py plugin <plugin_dir> <zip_name> [--binary <path> --platform <name>]... [--status <text>]
  python3 package.py master <out_zip> <zip>...

A plugin ZIP holds the plugin folder, XazaDSP Core, the test-signal generator, the build system and only the
binaries passed with --binary (never placeholders). MANIFEST.json lists every file with SHA-256, the versions
and the validation status; the master ZIP bundles plugin ZIPs with their own manifest.
Files are taken from git (tracked files only), so build folders and private material never leak in.
"""
import argparse
import datetime
import hashlib
import json
import os
import subprocess
import sys
import zipfile

LAB = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def tracked(path):
    out = subprocess.run(["git", "ls-files", "-z", "--", path], cwd=LAB, check=True, capture_output=True).stdout
    return [p for p in out.decode().split("\0") if p]


def add(zf, manifest, arc, data):
    if not data:
        raise SystemExit(f"refusing to package empty file: {arc}")
    zf.writestr(arc, data)
    manifest["files"].append({"path": arc, "bytes": len(data), "sha256": sha256(data)})


def plugin(args):
    pdir = os.path.relpath(os.path.abspath(args.plugin_dir), LAB)
    root = os.path.splitext(os.path.basename(args.zip_name))[0]
    commit = subprocess.run(["git", "rev-parse", "--short", "HEAD"], cwd=LAB, capture_output=True, text=True).stdout.strip()
    manifest = {"package": root, "created_utc": datetime.datetime.now(datetime.timezone.utc).isoformat(timespec="seconds"),
                "git_commit": commit, "validation": args.status or "see TEST_REPORT.md", "binaries": [], "files": []}
    for line in open(os.path.join(LAB, pdir, "CHANGELOG.md"), encoding="utf-8"):
        if line.startswith("## "):
            manifest["version"] = line[3:].split()[0]
            break
    os.makedirs(os.path.dirname(os.path.abspath(args.zip_name)), exist_ok=True)
    with zipfile.ZipFile(args.zip_name, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for sub in (pdir, "00_CORE", "11_TEST_SIGNALS", "14_BUILD_SYSTEM"):
            for f in tracked(sub):
                with open(os.path.join(LAB, f), "rb") as fh:
                    add(zf, manifest, f"{root}/{f}", fh.read())
        for b, plat in zip(args.binary or [], args.platform or []):
            b = os.path.abspath(b)
            base = os.path.dirname(b)
            for dirpath, _, files in os.walk(b) if os.path.isdir(b) else [(base, [], [os.path.basename(b)])]:
                for fn in files:
                    full = os.path.join(dirpath, fn)
                    arc = f"{root}/Binaries/{plat}/" + os.path.relpath(full, base).replace(os.sep, "/")
                    with open(full, "rb") as fh:
                        add(zf, manifest, arc, fh.read())
            manifest["binaries"].append({"platform": plat, "name": os.path.basename(b)})
        zf.writestr(f"{root}/MANIFEST.json", json.dumps(manifest, indent=2))
    print(f"{args.zip_name}: {len(manifest['files'])} files, binaries: {[x['platform'] for x in manifest['binaries']] or 'none'}")


def master(args):
    manifest = {"package": os.path.splitext(os.path.basename(args.out_zip))[0],
                "created_utc": datetime.datetime.now(datetime.timezone.utc).isoformat(timespec="seconds"), "packages": []}
    with zipfile.ZipFile(args.out_zip, "w", zipfile.ZIP_STORED) as zf:
        for z in args.zips:
            data = open(z, "rb").read()
            with zipfile.ZipFile(z) as inner:
                m = json.loads(inner.read(next(n for n in inner.namelist() if n.endswith("MANIFEST.json"))))
            zf.writestr(os.path.basename(z), data)
            manifest["packages"].append({"zip": os.path.basename(z), "sha256": sha256(data), "version": m.get("version"),
                                         "validation": m.get("validation"), "binaries": m.get("binaries")})
        zf.writestr("MANIFEST.json", json.dumps(manifest, indent=2))
    print(f"{args.out_zip}: {len(args.zips)} packages")


def main():
    ap = argparse.ArgumentParser()
    sp = ap.add_subparsers(dest="cmd", required=True)
    p = sp.add_parser("plugin"); p.add_argument("plugin_dir"); p.add_argument("zip_name")
    p.add_argument("--binary", action="append"); p.add_argument("--platform", action="append"); p.add_argument("--status")
    m = sp.add_parser("master"); m.add_argument("out_zip"); m.add_argument("zips", nargs="+")
    a = ap.parse_args()
    if a.cmd == "plugin" and len(a.binary or []) != len(a.platform or []):
        sys.exit("--binary and --platform must be given in pairs")
    plugin(a) if a.cmd == "plugin" else master(a)


if __name__ == "__main__":
    main()
