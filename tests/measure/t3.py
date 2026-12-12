from an import *
import pyloudnorm as pyln
M=pyln.Meter(fs)
def L(y): return M.integrated_loudness(y)
print('== GAIN STRUCTURE (music, in LUFS vs out LUFS)')
xin,_=sf.read(S+'music.wav'); Lin=L(xin)
cases=[('XazaEq',['g1=4','g5=3']),('XazaComp',['threshold=-24','ratio=3']),('XazaClip',['drive=6','ceiling=-6']),
 ('XazaSat',['drive=6']),('XazaSat',['drive=12']),('XazaSat',['drive=24']),('XazaSat',['drive=12','type=1']),('XazaSat',['drive=12','type=2']),
 ('XazaStereo',['wMid=150','wHigh=150']),('XazaMultiband',[]),('XazaDynEq',[]),('XazaDeEss',['threshold=-40']),
 ('XazaTransient',['attack=60']),('XazaTransient',['sustain=60']),('XazaSpectra',[]),('XazaSpectra',['compress=60']),('XazaSpectra',['impact=60']),
 ('XazaMaster',['ceiling=0'])]
for plug,pr in cases:
    x,y,lat,m=run(plug,'music.wav',*pr); print(f'{plug:14s} {" ".join(pr):28s} dLUFS {L(y)-Lin:+.2f}')
print('== ZIPPER: param step at half (1 kHz sine, HF burst vs steady)')
for plug,pr in [('XazaEq',['g3=0:12']),('XazaEq',['f3=500:2000','g3=9']),('XazaComp',['makeup=0:12']),('XazaClip',['output=0:-12']),
                ('XazaSat',['drive=0:18']),('XazaStereo',['output=0:-12']),('XazaMultiband',['gain2=0:12']),('XazaDeEss',['output=0:-12']),
                ('XazaTransient',['output=0:-12']),('XazaMaster',['eqOn=0:1','midGain=9']),('XazaMaster',['widthOn=0:1']),
                ('XazaSpectra',['output=0:-12']),('XalzaLimiter',['input=0:12']),('XalzaLimiter',['ceiling=0:-6'])]:
    x,y,lat,m=run(plug,'sine1000.wav',*pr); N=len(y); r,a=click(y,N//2+lat)
    print(f'{plug:14s} {" ".join(pr):24s} click {r:+6.1f} dB (abs {a:6.1f} dBFS)')
