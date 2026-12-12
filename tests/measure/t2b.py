from an import *
print('== ALIASING / THD (sine -6 dBFS)')
for plug,f0,pr in [('XazaClip',7000,['drive=12','ceiling=-6']),('XazaClip',15000,['drive=12','ceiling=-6']),
                   ('XazaSat',7000,['drive=12']),('XazaSat',15000,['drive=12']),('XazaSat',7000,['drive=12','type=3']),
                   ('XalzaLimiter',7000,['input=12','ceiling=-1']),('XazaMaster',7000,['eqOn=0','compOn=0','widthOn=0','satOn=1','satDrive=12','gain=0','ceiling=0'])]:
    x,y,lat,m=run(plug,f'sine{f0}.wav',*pr); a,h=nonharm(y,f0)
    print(f'{plug:13s} {f0:6d}Hz {" ".join(pr):45s} inharmonic(alias) {a:7.1f} dBc  harmonics {h:7.1f} dBc')

