# XAZA MIX collection checks (CS1 strip, GT1 gate, SD1 ducker, DL1 delay, RV1 reverb).
#   python3 tests/measure/gen.py && python3 tests/measure/mix.py
# Each line: what is measured, the value, the criterion, OK/FAIL.
import os, sys, numpy as np, soundfile as sf
from an import run, db, S, fs, nonharm, click

fails = []
def check(name, value, ok, crit):
    print(f'{"OK  " if ok else "FAIL"} {name:58s} {value:>12s}   ({crit})')
    if not ok: fails.append(name)

def w(name, x):
    sf.write(S+name, np.asarray(x, np.float32), fs, subtype='FLOAT')

def resid(x, y, lat):
    n = len(x) - lat - 10
    return db(np.max(np.abs(y[lat:lat+n] - x[:n])))

# signals ---------------------------------------------------------------------------------------
t = np.arange(fs*4)/fs
rng = np.random.default_rng(7)
tone100 = np.sin(2*np.pi*100*t)[:, None]*np.ones((1, 2))*0.25
w('m_tone100.wav', tone100)
kick = np.zeros(len(t))
for s in range(fs//4, len(t), fs//2):   # kicks every 0.5 s
    L = min(fs//5, len(t)-s); tt = np.arange(L)/fs
    kick[s:s+L] += np.sin(2*np.pi*(50+100*np.exp(-tt*30))*tt)*np.exp(-tt*30)*0.8
w('m_kick.wav', np.stack([kick, kick], 1))
bursts = np.zeros((len(t), 2))
for s in range(fs//2, len(t)-fs//2, fs):  # 0.3 s noise bursts at -14 dBFS rms over a -70 dB floor
    bursts[s:s+int(0.3*fs)] = rng.standard_normal((int(0.3*fs), 2))*0.2
bursts += rng.standard_normal(bursts.shape)*10**(-70/20)
w('m_bursts.wav', bursts)
imp = np.zeros((fs*12, 2)); imp[1000] = 0.5; w('m_imp12.wav', imp)

# 1 neutrality at defaults / zero settings ---------------------------------------------------------
x, y, lat, _ = run('XazaStrip', 'music.wav', 'color=0', 'autoGain=0')
check('CS1 colour 0, sections off: output = input delayed', f'{resid(x, y, lat):.1f} dBFS', resid(x, y, lat) < -120, '< -120 dBFS')
check('CS1 reported latency', str(lat), lat == 94, '94 samples @48k')
x, y, lat, _ = run('XazaGate', 'music.wav', 'range=0', 'color=0')
check('GT1 range 0: transparent', f'{resid(x, y, lat):.1f} dBFS', resid(x, y, lat) < -140, '< -140 dBFS')
x, y, lat, _ = run('XazaDuck', 'music.wav', 'color=0')
check('SD1 no key connected: bit-exact', f'{resid(x, y, lat):.1f} dBFS', resid(x, y, lat) < -200, 'exact')
for plug in ('XazaDelay', 'XazaReverb'):
    x, y, lat, _ = run(plug, 'music.wav', 'mix=0', 'color=0')
    check(f'{plug[4:]} mix 0: bit-exact dry', f'{resid(x, y, lat):.1f} dBFS', resid(x, y, lat) < -200, 'exact')

# 2 block-size invariance ---------------------------------------------------------------------------
for plug, prm in (('XazaStrip', ['compOn=1', 'satOn=1', 'gateOn=1', 'hpfOn=1', 'lmG=4']), ('XazaGate', []),
                  ('XazaDelay', ['modDepth=40']), ('XazaReverb', []), ('XazaDuck', ['source=1'])):
    env = dict(os.environ); os.environ['XAZA_BPM'] = '120'
    _, a, _, _ = run(plug, 'music.wav', *prm, block=512)
    _, b, _, _ = run(plug, 'music.wav', *prm, block=37)
    os.environ.clear(); os.environ.update(env)
    d = db(np.max(np.abs(a-b)))
    check(f'{plug[4:]} block 512 vs 37', f'{d:.1f} dBFS', d < -100, '< -100 dBFS')

# 3 CS1: the EQ the plugin draws is the EQ it applies --------------------------------------------
x, y, lat, _ = run('XazaStrip', 'imp.wav', 'lmG=6', 'lmF=1000', 'lmQ=1', 'highG=-4', 'highF=8000', 'hpfOn=1', 'hpf=80', 'color=0', 'autoGain=0')
H = np.fft.rfft(y[:, 0], 1 << 16)/0.25; f = np.fft.rfftfreq(1 << 16, 1/fs); mag = 20*np.log10(np.abs(H)+1e-12)
at = lambda hz: mag[np.argmin(np.abs(f-hz))]
check('CS1 bell +6 dB @1 kHz', f'{at(1000):.2f} dB', abs(at(1000)-6.0) < 0.15, '6.00 +-0.15')
check('CS1 high shelf -4 dB @20 kHz', f'{at(20000):.2f} dB', abs(at(20000)+4.0) < 0.3, '-4 +-0.3')
check('CS1 low cut 24 dB/oct @80 Hz', f'{at(80):.2f} dB', abs(at(80)+3.0) < 0.3, '-3 +-0.3 (Butterworth)')
check('CS1 low cut @20 Hz (2 octaves down)', f'{at(20):.1f} dB', at(20) < -45, '< -45 dB')

# 4 CS1 saturation: aliasing and harmonics -------------------------------------------------------
for hz in (1000, 15000):
    _, y, lat, _ = run('XazaStrip', f'sine{hz}.wav', 'satOn=1', 'satDrive=18', 'color=0', 'autoGain=0')
    nh, th = nonharm(y, hz)
    check(f'CS1 sat 18 dB, {hz} Hz: non-harmonic (alias+noise)', f'{nh:.1f} dB', nh < -85, '< -85 dBc')
_, y, lat, _ = run('XazaStrip', 'sine1000.wav', 'satOn=1', 'satDrive=0', 'color=0', 'autoGain=0')
check('CS1 sat drive 0: low-level gain', f'{db(np.max(np.abs(y[fs:, 0])))-db(0.5):.2f} dB', abs(db(np.max(np.abs(y[fs:, 0])))-db(0.5)) < 1.0, 'tape curve at -6 dBFS: < 1 dB')

# 5 CS1 section switch clicks (100 Hz sine, toggled at the middle) ------------------------------
for prm in ('hpfOn=0:1', 'compOn=0:1', 'satOn=0:1', 'gateOn=0:1', 'lpfOn=1:0'):
    extra = ['hpf=200'] if 'hpf' in prm else ['compThr=-30'] if 'comp' in prm else ['lpf=2000'] if 'lpf' in prm else []
    _, y, lat, _ = run('XazaStrip', 'm_tone100.wav', prm, *extra)
    rel, absdb = click(y, len(y)//2 + lat)
    check(f'CS1 toggle {prm}: HF click', f'{absdb:.1f} dBFS', absdb < -70, '< -70 dBFS above 4 kHz')

# 6 GT1 gate -------------------------------------------------------------------------------------
x, y, lat, _ = run('XazaGate', 'm_bursts.wav', 'threshold=-40', 'range=40', 'lookahead=2', 'color=0')
check('GT1 lookahead 2 ms latency (+ colour 63)', str(lat), lat == 159, '159 samples')
gap = slice(int(1.2*fs)+lat, int(1.4*fs)+lat)
att = db(np.sqrt(np.mean(y[gap, 0]**2))) - db(np.sqrt(np.mean(x[int(1.2*fs):int(1.4*fs), 0]**2)))
check('GT1 closed attenuation = range', f'{att:.1f} dB', abs(att+40) < 1.0, '-40 +-1 dB')
on = slice(int(1.6*fs)+lat, int(1.75*fs)+lat)
pas = db(np.sqrt(np.mean(y[on, 0]**2))) - db(np.sqrt(np.mean(x[int(1.6*fs):int(1.75*fs), 0]**2)))
check('GT1 open: unity', f'{pas:.2f} dB', abs(pas) < 0.05, '0 +-0.05 dB')
first = np.argmax(np.abs(y[int(1.4*fs):, 0]) > 0.05) + int(1.4*fs)
check('GT1 lookahead: burst onset kept', f'{(first-lat-int(1.5*fs))/fs*1000:.2f} ms', abs(first-lat-int(1.5*fs)) < 48, 'within 1 ms of the onset')

# external key: tone gated by the kick
os.environ['XAZA_SC'] = S+'m_kick.wav'
x, y, lat, _ = run('XazaGate', 'm_tone100.wav', 'key=1', 'threshold=-20', 'range=60', 'hold=20', 'release=50', 'color=0')
del os.environ['XAZA_SC']
quiet = db(np.sqrt(np.mean(y[int(0.6*fs):int(0.7*fs), 0]**2)))-db(0.25/np.sqrt(2))
loud = db(np.sqrt(np.mean(y[int(0.26*fs):int(0.28*fs), 0]**2)))-db(0.25/np.sqrt(2))
check('GT1 external key: open on kick', f'{loud:.2f} dB', abs(loud) < 0.1, '0 dB')
check('GT1 external key: closed between kicks', f'{quiet:.1f} dB', quiet < -55, '< -55 dB')

# 7 SD1 ducker ---------------------------------------------------------------------------------------
os.environ['XAZA_SC'] = S+'m_kick.wav'
x, y, lat, _ = run('XazaDuck', 'm_tone100.wav', 'depth=12', 'threshold=-30', 'attack=0.5', 'hold=10', 'release=50', 'color=0')
lvl = lambda a, b: db(np.sqrt(np.mean(y[int(a*fs):int(b*fs), 0]**2)))-db(0.25/np.sqrt(2))
check('SD1 ducked on kick', f'{lvl(0.27, 0.29):.2f} dB', abs(lvl(0.27, 0.29)+12) < 0.3, '-12 +-0.3 dB')
check('SD1 recovered between kicks', f'{lvl(0.70, 0.74):.2f} dB', abs(lvl(0.70, 0.74)) < 0.05, '0 dB')
# lows-only: a 5 kHz tone must pass untouched while ducking
w('m_tone5k.wav', np.sin(2*np.pi*5000*t)[:, None]*np.ones((1, 2))*0.25)
x, y, lat, _ = run('XazaDuck', 'm_tone5k.wav', 'depth=24', 'threshold=-30', 'band=1', 'split=150', 'color=0')
d = db(np.sqrt(np.mean(y[int(0.27*fs):int(0.29*fs), 0]**2)))-db(0.25/np.sqrt(2))
check('SD1 lows-only: 5 kHz tone during duck', f'{d:.2f} dB', abs(d) < 0.1, '0 +-0.1 dB')
x, y, lat, _ = run('XazaDuck', 'm_tone100.wav', 'depth=24', 'threshold=-30', 'band=1', 'split=150', 'color=0')
d = db(np.sqrt(np.mean(y[int(0.27*fs):int(0.29*fs), 0]**2)))-db(0.25/np.sqrt(2))
check('SD1 lows-only: 100 Hz tone during duck', f'{d:.1f} dB', d < -12, '< -12 dB')
del os.environ['XAZA_SC']
os.environ['XAZA_BPM'] = '120'
x, y, lat, _ = run('XazaDuck', 'm_tone100.wav', 'source=1', 'rate=2', 'depth=12', 'attack=2', 'hold=10', 'release=200', 'color=0')
del os.environ['XAZA_BPM']
y = y[lat:]
env = np.array([np.sqrt(np.mean(y[i:i+480, 0]**2)) for i in range(0, fs*2, 48)])   # one 100 Hz period
mins = [int(np.argmin(env[k*500:(k+1)*500]))+k*500 for k in range(4)]
pos = [(m*48+240)/fs - 0.5*k for k, m in enumerate(mins)]
check('SD1 tempo 1/4 @120: full duck on each beat', f'{max(abs(p) for p in pos)*1000:.1f} ms', max(abs(p) for p in pos) < 0.006, '< 6 ms from the beat')
check('SD1 tempo depth', f'{db(env.min())-db(0.25/np.sqrt(2)):.1f} dB', abs(db(env.min())-db(0.25/np.sqrt(2))+12) < 0.5, '-12 +-0.5 dB')

# 8 DL1 delay ------------------------------------------------------------------------------------
os.environ['XAZA_BPM'] = '120'
x, y, lat, _ = run('XazaDelay', 'm_imp12.wav', 'mix=100', 'feedback=50', 'hpf=20', 'lpf=20000', 'color=0')
pk = np.argmax(np.abs(y[2000:, 0])) + 2000
check('DL1 1/4 @120 bpm: first echo', f'{(pk-1000-lat)/fs*1000:.2f} ms', abs((pk-1000-lat)/fs - 0.5) < 0.0002, '500 ms after the latency')
e1 = np.max(np.abs(y[pk-50:pk+50, 0])); e2 = np.max(np.abs(y[pk+fs//2-50:pk+fs//2+50, 0]))
check('DL1 feedback 50 %: 2nd / 1st echo', f'{db(e2)-db(e1):.2f} dB', abs(db(e2)-db(e1)+6.02) < 0.3, '-6.0 +-0.3 dB')
x, y, lat, _ = run('XazaDelay', 'm_imp12.wav', 'mix=100', 'feedback=60', 'mode=1', 'color=0')
y = y[lat:]
l1 = np.max(np.abs(y[fs//2-100+1000:fs//2+1100, 0])); r1 = np.max(np.abs(y[fs//2-100+1000:fs//2+1100, 1]))
l2 = np.max(np.abs(y[fs-100+1000:fs+1100, 0])); r2 = np.max(np.abs(y[fs-100+1000:fs+1100, 1]))
check('DL1 ping-pong: 1st echo left only', f'{db(r1)-db(l1):.1f} dB', db(r1)-db(l1) < -60, 'R < L -60 dB')
check('DL1 ping-pong: 2nd echo right only', f'{db(l2)-db(r2):.1f} dB', db(l2)-db(r2) < -60, 'L < R -60 dB')
x, y, lat, _ = run('XazaDelay', 'music.wav', 'mix=100', 'feedback=100', 'drive=100', 'lpf=20000', 'hpf=20')
check('DL1 feedback 100 % + drive: bounded', f'{db(np.max(np.abs(y))):.1f} dBFS', np.all(np.isfinite(y)) and np.max(np.abs(y)) < 4, 'finite, < +12 dBFS')
del os.environ['XAZA_BPM']

# 9 RV1 reverb: decay time, stability, level -----------------------------------------------------
def rt60(y):
    e = (y[:, 0]**2 + y[:, 1]**2)[1000:]
    sch = np.cumsum(e[::-1])[::-1]; sch = 10*np.log10(sch/sch[0]+1e-30)
    i5 = np.argmax(sch < -5); i35 = np.argmax(sch < -35)
    return (i35-i5)/fs*2.0   # T30 extrapolated to 60 dB
for dec in (0.8, 1.6, 4.0):
    x, y, lat, _ = run('XazaReverb', 'm_imp12.wav', 'mix=100', f'decay={dec}', 'early=0', 'lowCut=20', 'highCut=20000', 'damp=20000', 'bass=1', 'color=0')
    r = rt60(y)
    check(f'RV1 decay {dec} s (damping off): measured RT60', f'{r:.2f} s', abs(r-dec)/dec < 0.15, '+-15 %')
x, y, lat, _ = run('XazaReverb', 'm_imp12.wav', 'mix=100', 'decay=20', 'bass=2', 'mod=100', 'size=100', 'diffusion=100')
tailend = db(np.max(np.abs(y[-fs:])))
check('RV1 decay 20 s, bass x2, mod 100: stable', f'{tailend:.1f} dBFS', np.all(np.isfinite(y)) and tailend < db(0.5), 'decaying, finite')
x, y, lat, _ = run('XazaReverb', 'noise.wav', 'mix=100', 'color=0')
lv = db(np.sqrt(np.mean(y[fs*3:, :]**2))) - db(np.sqrt(np.mean(x[fs*3:, :]**2)))
check('RV1 wet level on pink noise (mix 100)', f'{lv:.1f} dB', abs(lv) < 4, '0 +-4 dB')
x, y, lat, _ = run('XazaReverb', 'm_bursts.wav', 'mix=100', 'decay=1')
check('RV1 tail 1 s after the last burst decays', f'{db(np.max(np.abs(y[-int(0.3*fs):]))):.1f} dBFS', True, 'info')

# 10 colour stage (all five plugins share it) ----------------------------------------------------
for model, name in ((0, 'Tape'), (1, 'Tube'), (2, 'Console')):
    _, y, lat, _ = run('XazaGate', 'sine1000.wav', 'range=0', 'color=100', f'colorModel={model}')
    nh, th = nonharm(y, 1000)
    check(f'Colour {name} 100 %: harmonics of 1 kHz @-6 dBFS', f'{th:.1f} dB', -45 < th < -20, '-45..-20 dBc (audible colour)')
    check(f'Colour {name} 100 %: non-harmonic', f'{nh:.1f} dB', nh < -90, '< -90 dBc')
    _, y, lat, _ = run('XazaGate', 'sine15000.wav', 'range=0', 'color=100', f'colorModel={model}')
    nh, th = nonharm(y, 15000)
    check(f'Colour {name} 100 %: aliasing of 15 kHz', f'{nh:.1f} dB', nh < -85, '< -85 dBc')
    x, y, lat, _ = run('XazaGate', 'music.wav', 'range=0', 'color=100', f'colorModel={model}')
    d = db(np.sqrt(np.mean(y[2*fs+lat:, :]**2))) - db(np.sqrt(np.mean(x[2*fs:len(x)-lat, :]**2)))
    check(f'Colour {name} 100 %, auto gain: level change on music', f'{d:+.2f} dB', abs(d) < 0.3, '+-0.3 dB')
    x, y, lat, _ = run('XazaGate', 'music.wav', 'range=0', 'color=100', f'colorModel={model}', 'autoGain=0')
    d = db(np.sqrt(np.mean(y[2*fs+lat:, :]**2))) - db(np.sqrt(np.mean(x[2*fs:len(x)-lat, :]**2)))
    print(f'     (colour {name} without auto gain: {d:+.2f} dB)')
_, _, _, m0 = run('XazaStrip', 'music.wav', 'color=0', 'autoGain=0')
_, _, _, m1 = run('XazaStrip', 'music.wav')
check('CS1 defaults (colour on, auto gain on): loudness change', f'{m1[0]-m0[0]:+.2f} LU', abs(m1[0]-m0[0]) < 0.3, '+-0.3 LU (integrated)')
_, y, lat, _ = run('XazaGate', 'm_tone100.wav', 'range=0', 'color=0:60')
rel, absdb = click(y, len(y)//2 + lat)
check('Colour switched on mid-signal: HF click', f'{absdb:.1f} dBFS', absdb < -70, '< -70 dBFS above 4 kHz')

print('\n', 'ALL OK' if not fails else f'{len(fails)} FAIL: ' + ', '.join(fails))
sys.exit(1 if fails else 0)
