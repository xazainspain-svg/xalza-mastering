from an import *
import pyloudnorm as pyln
print('== EQ bell +6 dB @ 15 kHz vs analog (zero latency), autoGain off')
def ana(f,f0,q,g):
    A=10**(g/40); W=f/f0
    return 10*np.log10(((1-W**2)**2+(W*A/q)**2)/((1-W**2)**2+(W/(A*q))**2))
for f0,q,g in [(15000,0.71,6),(15000,2,6),(12000,1,-12),(18000,0.71,9)]:
    lat,meas,mn,mx,f,mag=imp_resp('XazaEq','on1=1','shape1=0',f'f1={f0}',f'g1={g}',f'q1={q}','on2=0','on3=0','on4=0','on5=0','on6=0','autoGain=0')
    err=mag-ana(f,f0,q,g); sel=f<20000
    print(f'  {f0} Hz Q{q} {g:+} dB: max |error| {np.max(np.abs(err[sel])):.2f} dB  (at 10k {resp_at(f,err,10000):+.2f}, 19k {resp_at(f,err,19000):+.2f})')
print('== CLICKS (100 Hz sine, step at half)')
for plug,pr in [('XazaComp',['makeup=0:12']),('XazaEq',['g3=0:12']),('XazaSat',['drive=0:18']),('XazaClip',['output=0:-12'])]:
    x,y,lat,m=run(plug,'sine100.wav',*pr); N=len(y); r,a=click(y,N//2+lat)
    print(f'  {plug:10s} {" ".join(pr):16s} abs {a:6.1f} dBFS')
print('== DE-ESS (sib.wav, threshold -40): reduction 1 kHz vs 7 kHz')
for mode in [0,1,2]:
    lat,meas,mn,mx,f,mag=imp_resp('XazaDeEss',f'mode={mode}','threshold=-60')
    x,y,lat,m=run('XazaDeEss','sib.wav',f'mode={mode}','threshold=-40')
    xa,ya=align(x,y,lat)
    def band(s,lo,hi): return rms(sosfilt(butter(4,[lo,hi],'band',fs=fs,output='sos'),s[:,0]))
    print(f'  mode {mode}: 1k {band(ya,800,1200)-band(xa,800,1200):+.2f} dB  7k {band(ya,6000,8000)-band(xa,6000,8000):+.2f} dB  12k {band(ya,11000,13000)-band(xa,11000,13000):+.2f} dB')
print('== CLIP / SAT aliasing (sine -6 dBFS)')
for plug,f0,pr in [('XazaClip',7000,['drive=12','ceiling=-6']),('XazaClip',15000,['drive=12','ceiling=-6']),
                   ('XazaSat',15000,['drive=12']),('XazaSat',7000,['drive=12','type=3']),('XazaSat',15000,['drive=12','type=3'])]:
    x,y,lat,m=run(plug,f'sine{f0}.wav',*pr); a,h=nonharm(y,f0)
    print(f'  {plug:9s} {f0:6d} {" ".join(pr):22s} alias {a:7.1f} dBc')
M=pyln.Meter(fs); xin,_=sf.read(S+'music.wav')
for pr in [[],['drive=6','ceiling=-6']]:
    x,y,lat,m=run('XazaClip','music.wav',*pr); print('  CLIP', pr, f'dLUFS {M.integrated_loudness(y)-M.integrated_loudness(xin):+.2f}')
