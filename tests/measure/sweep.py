# Whole-collection health sweep: one line per plugin at default settings.
#   lat    reported latency vs measured (impulse peak position, -1 = no clear peak)
#   flat   max |dB| deviation of the default impulse response 20 Hz..20 kHz
#   blk    max |difference| between block 512 and odd block 37 on music (dBFS, block-size invariance)
#   sr     latency reported at 44.1 / 96 kHz (must scale or stay fixed as designed)
#   cpu    % of one core for stereo music at 48 kHz, block 512 (time inside processBlock)
#   nan    any non-finite output at extreme parameter values (all params at min, then at max)
#   byp    host bypass: residual vs the input delayed by the latency (dBFS) / HF click when toggled on a 100 Hz sine (dB vs steady)
#   tail   output level 1 s after a burst ends (dBFS) -> denormal / ringing check
import os, sys, time, subprocess, re, numpy as np, soundfile as sf
from an import run, imp_resp, db, S, B, fs
from scipy.signal import resample_poly

plugs = sys.argv[1:] or ['XazaEq','XazaDynEq','XazaComp','XazaMultiband','XazaDeEss','XazaTransient','XazaImpact','XazaMicro',
         'XazaExpand','XazaClip','XazaSat','XazaStereo','XazaStereoFix','XazaReference','XazaMaster','XazaSpectra','XalzaLimiter','XazaMaximizer']

def params(plug):
    r = subprocess.run([f'{B}M_{plug}', S+'imp.wav', '/tmp/x.wav', '512', '__list=0'], capture_output=True, text=True)
    return [l.strip() for l in r.stdout.splitlines()[1:] if l.strip()]

def resample_sig(name, sr):
    out = f'{S}{name[:-4]}_{sr}.wav'
    if not os.path.exists(out):
        x, _ = sf.read(S+name); sf.write(out, resample_poly(x, sr//100 if sr != 44100 else 441, 480, axis=0).astype(np.float32), sr, subtype='FLOAT')
    return os.path.basename(out)

burst = S+'burst.wav'
if not os.path.exists(burst):
    x = np.zeros((fs*3, 2)); x[:fs] = np.random.default_rng(3).standard_normal((fs, 2))*0.2; sf.write(burst, x.astype(np.float32), fs, subtype='FLOAT')

for plug in plugs:
    lat, meas, mn, mx, f, mag = imp_resp(plug)
    flat = max(abs(mn), abs(mx))
    r = subprocess.run([f'{B}M_{plug}', S+'music.wav', '/tmp/x.wav', '512'], capture_output=True, text=True); cpu = float(re.search(r'cpu (\S+)', r.stdout).group(1))
    x, y512, _, _ = run(plug, 'music.wav')
    _, y37, _, _ = run(plug, 'music.wav', block=37)
    blk = db(np.max(np.abs(y512-y37)))
    lats = []
    for sr in (44100, 96000):
        r = subprocess.run([f'{B}M_{plug}', S+resample_sig('music.wav', sr), '/tmp/x.wav', '512'], capture_output=True, text=True)
        lats.append(int(re.search(r'latency (\d+)', r.stdout).group(1)))
    _, yb, _, _ = run(plug, 'burst.wav'); tail = db(np.max(np.abs(yb[2*fs:])))
    x, yb1, latb, _ = run(plug, 'music.wav', 'bypass=1'); xa, ya = x[:len(x)-latb], yb1[latb:]
    byp = db(np.max(np.abs(ya[fs:]-xa[fs:])))
    from an import click
    _, ys, _, _ = run(plug, 'sine100.wav', 'bypass=0:1'); bclk, _ = click(ys, len(ys)//2 + 0)
    nan = []
    for which in ('min', 'max'):
        args = []
        for p in [q for q in params(plug) if q != 'bypass']:
            args.append(f'{p}=__{which}')
        r = subprocess.run([f'{B}M_{plug}', S+'music.wav', '/tmp/xe.wav', '512', *args], capture_output=True, text=True)
        ye, _ = sf.read('/tmp/xe.wav')
        if not np.all(np.isfinite(ye)): nan.append(which)
        elif np.max(np.abs(ye)) > 8: nan.append(f'{which}:{db(np.max(np.abs(ye))):+.0f}dB')
    print(f'{plug:14s} lat {lat:5d}/{meas:5d}  flat {flat:6.3f} dB  blk {blk:7.1f}  sr44/96 {lats[0]}/{lats[1]}  cpu {cpu:5.2f}%  byp {byp:7.1f}/{bclk:+5.1f}  tail {tail:7.1f}  ext {",".join(nan) or "ok"}', flush=True)
