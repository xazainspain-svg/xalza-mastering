# XAZA MIX pack checks: compressors FC1/OC1/BC1/VC1, equalisers CQ1/PQ1, modulation MO1,
# vocal de-esser VD1.   python3 tests/measure/gen.py && python3 tests/measure/mixpack.py
import os, numpy as np, soundfile as sf
from an import run, db, S, fs, nonharm, imp_resp, resp_at
from scipy.signal import lfilter
def kw(y):   # BS.1770 K-weighting @48 kHz
    y = lfilter([1.53512485958697, -2.69169618940638, 1.19839281085285], [1, -1.69065929318241, 0.73248077421585], y, axis=0)
    return lfilter([1, -2, 1], [1, -1.99004745483398, 0.99007225036621], y, axis=0)

fails = []
def check(name, value, ok, crit):
    print(f'{"OK  " if ok else "FAIL"} {name:58s} {value:>12s}   ({crit})')
    if not ok: fails.append(name)
def w(name, x): sf.write(S+name, np.asarray(x, np.float32), fs, subtype='FLOAT')
def resid(x, y, lat):
    n = len(x) - lat - 10
    return db(np.max(np.abs(y[lat:lat+n] - x[:n])))
def steady(y, a=2.0, b=3.0): return db(np.max(np.abs(y[int(a*fs):int(b*fs), 0])))

t = np.arange(fs*4)/fs
for name, lvl, hz in [('p_1k_m6.wav', -6, 1000), ('p_1k_m2.wav', -2, 1000), ('p_100_m6.wav', -6, 100)]:
    w(name, np.stack([np.sin(2*np.pi*hz*t)]*2, 1)*10**(lvl/20))
mix2 = np.sin(2*np.pi*300*t)*10**(-12/20) + np.sin(2*np.pi*7000*t)*10**(-6/20)
w('p_300_7k.wav', np.stack([mix2]*2, 1))
step = np.where(t < 2, 10**(-40/20), 10**(-6/20))*np.sin(2*np.pi*1000*t)
w('p_step.wav', np.stack([step]*2, 1))

comps = ['XazaFet', 'XazaOpto', 'XazaBus', 'XazaVariMu']
# 1 neutrality / latency --------------------------------------------------------------------------
for p in comps:
    x, y, lat, _ = run(p, 'music.wav', 'mix=0', 'color=0', 'autoGain=0')
    r = resid(x, y, lat)
    check(f'{p} mix 0, colour 0: output = input delayed', f'{r:.1f} dBFS', r < -120, '< -120 dBFS')
    check(f'{p} latency', str(lat), lat == 63, '63 samples (colour stage)')
for p, args in [('XazaConsoleEq', []), ('XazaPassiveEq', []), ('XazaMod', ['mix=0']), ('XazaSibilance', ['range=0'])]:
    x, y, lat, _ = run(p, 'music.wav', 'color=0', 'autoGain=0', *args)
    r = resid(x, y, lat)
    check(f'{p} neutral settings, colour 0: output = input', f'{r:.1f} dBFS', r < -120, '< -120 dBFS')
    check(f'{p} latency', str(lat), lat == 63, '63 samples')

# 2 static curves (steady 1 kHz, colour 0, auto gain off) ------------------------------------------
cases = [
  ('XazaBus', 'p_1k_m6.wav', ['threshold=-20', 'ratio=2'], -6 - 14*0.75, 'BC1 thr -20 4:1, -6 dBFS'),
  ('XazaFet', 'p_1k_m6.wav', ['ratio=0'], -6 - 12*0.75, 'FC1 4:1 (thr -18), -6 dBFS'),
  ('XazaOpto', 'p_1k_m6.wav', ['reduction=40'], -6 - 12*(2/3), 'OC1 PR 40 (thr -18, 3:1), -6 dBFS'),
  ('XazaVariMu', 'p_1k_m2.wav', ['threshold=-20', 'ratio=4'], -2 + (np.log(4)*6 - 18), 'VC1 thr -20 4:1, -2 dBFS (ratio grows)'),
]
for p, sig, a, want, name in cases:
    x, y, lat, _ = run(p, sig, 'color=0', 'autoGain=0', *a)
    got = steady(y)
    check(f'{name}: output', f'{got:.2f} dB', abs(got - want) < 0.3, f'{want:.2f} +-0.3 dB')
# 3 distortion of the gain cell (no ripple from the detector) ------------------------------------
for p, a in [('XazaFet', ['ratio=3', 'input=12', 'release=50', 'attack=0.02']), ('XazaBus', ['threshold=-30', 'ratio=3', 'attack=0', 'release=0']),
             ('XazaOpto', ['reduction=80']), ('XazaVariMu', ['threshold=-30', 'ratio=8', 'attack=0', 'release=0'])]:
    x, y, lat, _ = run(p, 'p_100_m6.wav', 'color=0', 'autoGain=0', *a)
    nh, th = nonharm(y, 100, skip=fs*2)
    check(f'{p} heavy GR, 100 Hz, fastest times: THD', f'{th:.1f} dBc', th < -70, '< -70 dBc')
# 4 auto gain: level on music with compression and colour ------------------------------------------
for p, a in [('XazaFet', ['input=18']), ('XazaOpto', ['reduction=60']), ('XazaBus', ['threshold=-24', 'ratio=2']), ('XazaVariMu', ['threshold=-26', 'input=6'])]:
    _, y0, _, _ = run(p, 'music.wav', 'mix=0', 'color=0', 'autoGain=0')
    _, y1, _, _ = run(p, 'music.wav', *a)
    d = 10*np.log10(np.mean(kw(y1)[3*fs:]**2)/np.mean(kw(y0)[3*fs:]**2))   # K-weighted, after the 1.5 s learning window
    check(f'{p} compressing + colour, auto gain: level change', f'{d:+.2f} dB', abs(d) < 0.5, '+-0.5 dB K-weighted (after 3 s)')
# 5 ballistics: BC1 attack 10 ms on a 34 dB step ---------------------------------------------------
x, y, lat, _ = run('XazaBus', 'p_step.wav', 'color=0', 'autoGain=0', 'threshold=-26', 'ratio=3', 'attack=4', 'release=3')
env = np.abs(y[:, 0]); s0 = int(2*fs) + lat
pk = np.array([env[s0+i*48:s0+(i+1)*48].max() for i in range(200)])
final = pk[-20:].mean(); first = pk[0]
target = first - (first - final)*(1 - np.exp(-1))
tc = np.argmax(pk <= target)*1.0
check('BC1 attack 10 ms: time to 63 % of the reduction', f'{tc:.0f} ms', 6 <= tc <= 16, '10 ms (+-6, 1 ms grid; detector smoothing)')
# 6 external key (BC1) -------------------------------------------------------------------------------
os.environ['XAZA_SC'] = S + 'm_kick.wav'
x, y, lat, _ = run('XazaBus', 'm_tone100.wav', 'key=1', 'threshold=-30', 'ratio=3', 'attack=0', 'release=0', 'color=0', 'autoGain=0')
del os.environ['XAZA_SC']
on = db(np.max(np.abs(y[int(0.27*fs)+lat:int(0.30*fs)+lat, 0]))); off = db(np.max(np.abs(y[int(0.65*fs)+lat:int(0.70*fs)+lat, 0])))
check('BC1 external key: ducked on the kick', f'{on-off:.1f} dB', on - off < -6, '< -6 dB vs between kicks')

# 7 equalisers (impulse, colour 0) -------------------------------------------------------------------
lat, _, _, _, f, mag = imp_resp('XazaConsoleEq', 'color=0', 'autoGain=0', 'lmG=6', 'lmF=600', 'qMode=0')
check('CQ1 LMF +6 dB @600 Hz', f'{resp_at(f, mag, 600):.2f} dB', abs(resp_at(f, mag, 600) - 6) < 0.15, '6 +-0.15')
lat, _, _, _, f, mag = imp_resp('XazaConsoleEq', 'color=0', 'autoGain=0', 'hfG=-6', 'hfF=8000')
check('CQ1 HF shelf -6 @20 kHz', f'{resp_at(f, mag, 19500):.2f} dB', abs(resp_at(f, mag, 19500) + 6) < 0.4, '-6 +-0.4')
lat, _, _, _, f, mag = imp_resp('XazaConsoleEq', 'color=0', 'autoGain=0', 'hpfOn=1', 'hpf=100')
check('CQ1 HPF 24 dB/oct @100 Hz', f'{resp_at(f, mag, 100):.2f} dB', abs(resp_at(f, mag, 100) + 3) < 0.3, '-3 +-0.3')
_, _, _, _, f, m1 = imp_resp('XazaConsoleEq', 'color=0', 'autoGain=0', 'hmG=12', 'hmF=3000', 'hmQ=1', 'qMode=1')
_, _, _, _, f, m2 = imp_resp('XazaConsoleEq', 'color=0', 'autoGain=0', 'hmG=3', 'hmF=3000', 'hmQ=1', 'qMode=1')
bw = lambda m, g: np.sum(m > g/2)
check('CQ1 proportional Q: +12 dB narrower than +3 dB', f'{bw(m1, 12)/bw(m2, 3):.2f}', bw(m1, 12) < bw(m2, 3), 'ratio < 1')
lat, _, _, _, f, mag = imp_resp('XazaPassiveEq', 'color=0', 'autoGain=0', 'highBoost=5', 'highF=4', 'bandwidth=5')
check('PQ1 high boost 5 @10 kHz', f'{resp_at(f, mag, 10000):.2f} dB', abs(resp_at(f, mag, 10000) - 8) < 0.3, '+8 +-0.3')
lat, _, _, _, f, mag = imp_resp('XazaPassiveEq', 'color=0', 'autoGain=0', 'lowF=2', 'lowBoost=5', 'lowAtten=5')
check('PQ1 low boost+atten 60 Hz: bump at the bottom', f'{resp_at(f, mag, 30):.1f} dB', resp_at(f, mag, 30) > 1.0, '> +1 dB @30 Hz')
check('PQ1 low boost+atten 60 Hz: dip above', f'{resp_at(f, mag, 200):.1f} dB', resp_at(f, mag, 200) < -1.0, '< -1 dB @200 Hz')
_, _, _, ma = run('XazaConsoleEq', 'music.wav', 'color=0', 'autoGain=0')
_, _, _, mb = run('XazaConsoleEq', 'music.wav', 'lmG=6', 'hfG=6', 'color=60')
check('CQ1 +6/+6 boosts + colour, auto gain: loudness change', f'{mb[0]-ma[0]:+.2f} LU', abs(mb[0]-ma[0]) < 0.5, '+-0.5 LU')

# 8 modulation ----------------------------------------------------------------------------------------
for mode, a in [(0, []), (1, ['feedback=95', 'depth=100']), (2, ['feedback=95', 'depth=100'])]:
    x, y, lat, _ = run('XazaMod', 'music.wav', f'mode={mode}', 'mix=100', *a)
    ok = np.all(np.isfinite(y)) and np.max(np.abs(y)) < 4
    check(f'MO1 mode {mode} extreme settings: bounded', f'{db(np.max(np.abs(y))):.1f} dBFS', ok, 'finite, < +12 dBFS')
x, y, lat, _ = run('XazaMod', 'noise.wav', 'mode=2', 'mix=50', 'depth=0', 'feedback=0', 'color=0', 'autoGain=0')
Y = np.abs(np.fft.rfft(y[fs:fs*3, 0])); fr = np.fft.rfftfreq(2*fs, 1/fs)
X = np.abs(np.fft.rfft(x[fs-lat:fs*3-lat, 0])) + 1e-12
H = 20*np.log10(np.convolve(Y/X, np.ones(16)/16, 'same'))
for want in (200, 746):   # 6 first-order all-passes at 200 Hz: 540 deg at 200 Hz, 900 deg at 3.73 x 200
    sel = (fr > want*0.8) & (fr < want*1.25)
    nf = fr[sel][np.argmin(H[sel])]; depth = H[sel].min()
    check(f'MO1 phaser (depth 0): notch near {want} Hz', f'{nf:.0f} Hz {depth:.0f} dB', abs(nf - want) < want*0.1 and depth < -15, f'{want} Hz, < -15 dB')

# 9 de-esser ------------------------------------------------------------------------------------------
x, y, lat, _ = run('XazaSibilance', 'p_300_7k.wav', 'color=0', 'autoGain=0', 'freq=7000', 'threshold=-40', 'range=8')
Y = np.abs(np.fft.rfft(y[2*fs:3*fs, 0])); X = np.abs(np.fft.rfft(x[2*fs:3*fs, 0]))
g7 = db(Y[7000]/X[7000]); g3 = db(Y[300]/X[300])
check('VD1 split: 7 kHz reduced by the range', f'{g7:.2f} dB', abs(g7 + 8) < 0.3, '-8 +-0.3 dB')
check('VD1 split: 300 Hz untouched', f'{g3:.2f} dB', abs(g3) < 0.05, '0 +-0.05 dB')
x, y, lat, _ = run('XazaSibilance', 'p_300_7k.wav', 'color=0', 'autoGain=0', 'freq=7000', 'threshold=-40', 'range=8', 'mode=1')
Y = np.abs(np.fft.rfft(y[2*fs:3*fs, 0]))
check('VD1 wide: 300 Hz follows the reduction', f'{db(Y[300]/X[300]):.2f} dB', abs(db(Y[300]/X[300]) + 8) < 0.3, '-8 +-0.3 dB')
x, y, lat, _ = run('XazaSibilance', 'p_300_7k.wav', 'color=0', 'autoGain=0', 'freq=7000', 'threshold=-40', 'range=8', 'detect=1')
Y = np.abs(np.fft.rfft(y[2*fs:3*fs, 0]))
check('VD1 relative: band louder than voice -> reduced', f'{db(Y[7000]/X[7000]):.2f} dB', db(Y[7000]/X[7000]) < -6, '< -6 dB')

# 10 block-size invariance ----------------------------------------------------------------------------
for p in comps + ['XazaConsoleEq', 'XazaPassiveEq', 'XazaMod', 'XazaSibilance']:
    _, a, _, _ = run(p, 'music.wav', block=512)
    _, b, _, _ = run(p, 'music.wav', block=37)
    r = db(np.max(np.abs(a - b)))
    check(f'{p} block 512 vs 37', f'{r:.1f} dBFS', r < -100, '< -100 dBFS')

print('\n', 'ALL OK' if not fails else f'{len(fails)} FAILED: {fails}')
