#!/usr/bin/env python3
"""Builds one shard of the Windows beta plug-ins listed in beta_plugins.txt and copies their VST3 bundles
to <out>. Usage: build_shard.py <shard> <shards> <out>. Item i belongs to shard i % shards."""
import pathlib, shutil, subprocess, sys

shard, shards, out = int(sys.argv[1]), int(sys.argv[2]), pathlib.Path(sys.argv[3])
here = pathlib.Path(__file__).resolve().parent
items = [l.split('|') for l in (here / 'beta_plugins.txt').read_text().splitlines() if l.strip() and not l.startswith('#')]
out.mkdir(parents=True, exist_ok=True)
for i, (src, bdir, flags, target) in enumerate(items):
    if i % shards != shard:
        continue
    src, bdir, flags, target = src.strip(), bdir.strip(), flags.split(), target.strip()
    print(f'== {src}', flush=True)
    subprocess.run(['cmake', '-S', src, '-B', bdir, *flags], check=True)
    cmd = ['cmake', '--build', bdir, '--config', 'Release', '--parallel', '4']
    if target:
        cmd += ['--target', target]
    subprocess.run(cmd, check=True)
    bundles = [p for p in pathlib.Path(bdir).rglob('*.vst3')
               if p.is_dir() and 'Release' in p.parts and 'Contents' not in p.parts]
    if not bundles:
        sys.exit(f'no VST3 bundle found in {bdir}')
    shutil.copytree(bundles[0], out / bundles[0].name, dirs_exist_ok=True)
    print(f'   -> {bundles[0].name}', flush=True)
