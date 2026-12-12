from an import *
import pyloudnorm as pyln
M=pyln.Meter(fs)
def L(y): return M.integrated_loudness(y)
def safe(plug,sig,*pr):
    try: return run(plug,sig,*pr)
    except SystemExit: return None
print('== GAIN STRUCTURE (music, dLUFS; criterion +-0.5 with auto gain)')
xin,_=sf.read(S+'music.wav'); Lin=L(xin)
cases=[('XazaEq',['g1=4','g5=3']),('XazaEq',['g3=-6']),('XazaComp',['threshold=-24','ratio=3']),
 ('XazaSat',['drive=6']),('XazaSat',['drive=12']),('XazaSat',['drive=24']),('XazaSat',['drive=12','type=1']),('XazaSat',['drive=12','type=2']),
 ('XazaStereo',['wMid=150','wHigh=150']),('XazaMultiband',[]),('XazaMultiband',['thr2=-30','ratio2=4']),('XazaDynEq',[]),('XazaDeEss',['threshold=-40']),
 ('XazaTransient',['attack=60']),('XazaTransient',['sustain=60']),('XazaSpectra',[]),('XazaSpectra',['compress=60']),('XazaImpact',['impact=60']),
 ('XazaExpand',['restore=60']),('XazaMicro',['micro=60'])]
for plug,pr in cases:
    r=safe(plug,'music.wav',*pr)
    if r: print(f'{plug:14s} {" ".join(pr):28s} dLUFS {L(r[1])-Lin:+.2f}')
print('== ZIPPER (criterion abs < -90 dBFS)')
for plug,pr in [('XazaEq',['g3=0:12']),('XazaEq',['f3=500:2000','g3=9']),('XazaComp',['makeup=0:12']),('XazaClip',['output=0:-12']),
                ('XazaSat',['drive=0:18']),('XazaStereo',['output=0:-12']),('XazaMultiband',['gain2=0:12']),('XazaDeEss',['output=0:-12']),
                ('XazaTransient',['output=0:-12']),('XazaMaster',['midGain=0:9']),('XazaSpectra',['output=0:-12']),('XalzaLimiter',['input=0:12']),('XalzaLimiter',['ceiling=0:-6'])]:
    r=safe(plug,'sine1000.wav',*pr)
    if r:
        x,y,lat,m=r; N=len(y); a,b=click(y,N//2+lat)
        print(f'{plug:14s} {" ".join(pr):24s} click {a:+6.1f} dB (abs {b:6.1f} dBFS)')
