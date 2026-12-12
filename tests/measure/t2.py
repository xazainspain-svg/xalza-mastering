from an import *
print('== TRUE PEAK (ceiling -1 dBTP target)')
for plug,sig,pr in [('XalzaLimiter','music.wav',['input=12','ceiling=-1']),('XalzaLimiter','music.wav',['input=18','ceiling=-1']),
                    ('XalzaLimiter','isp.wav',['input=6','ceiling=-1']),('XalzaLimiter','music.wav',['input=12','ceiling=-1','clip=100']),
                    ('XazaMaster','music.wav',['eqOn=0','compOn=0','widthOn=0','gain=12','ceiling=-1']),
                    ('XazaMaster','isp.wav',['eqOn=0','compOn=0','widthOn=0','gain=6','ceiling=-1']),
                    ('XazaClip','music.wav',['drive=12','ceiling=-1']),('XazaClip','isp.wav',['drive=6','ceiling=-1'])]:
    x,y,lat,m=run(plug,sig,*pr); y=y[fs//2:]
    print(f'{plug:13s} {sig:10s} {" ".join(pr):40s} SP {sp(y):+.2f}  TP16x {tp(y):+.2f}' + (f'  meterTP {m[1]:+.2f}' if m else ''))
print('== ALIASING / THD (sine -6 dBFS)')
for plug,f0,pr in [('XazaClip',7000,['drive=12','ceiling=-6']),('XazaClip',15000,['drive=12','ceiling=-6']),
                   ('XazaSat',7000,['drive=12']),('XazaSat',15000,['drive=12']),('XazaSat',7000,['drive=12','type=3']),
                   ('XalzaLimiter',7000,['input=12','ceiling=-1']),('XazaMaster',7000,['eqOn=0','compOn=0','widthOn=0','satOn=1','satDrive=12','gain=0','ceiling=0'])]:
    x,y,lat,m=run(plug,f'sine{f0}.wav',*pr); a,h=nonharm(y,f0)
    print(f'{plug:13s} {f0:6d}Hz {" ".join(pr):45s} inharmonic(alias) {a:7.1f} dBc  harmonics {h:7.1f} dBc')
