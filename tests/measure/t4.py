from an import *
print('== ZIPPER on 100 Hz sine')
for plug,pr in [('XazaEq',['g3=0:12']),('XazaComp',['makeup=0:12']),('XazaClip',['output=0:-12']),('XazaSat',['drive=0:18']),
                ('XazaStereo',['output=0:-12']),('XazaMultiband',['gain1=0:12']),('XazaDynEq',['output=0:-12']),('XazaDeEss',['output=0:-12']),
                ('XazaTransient',['output=0:-12']),('XazaMaster',['eqOn=0:1','lowGain=9']),('XazaSpectra',['output=0:-12']),('XalzaLimiter',['input=0:12','ceiling=0'])]:
    x,y,lat,m=run(plug,'sine100.wav',*pr,block=480); N=len(y); r,a=click(y,N//2+lat,lo=2000)
    print(f'{plug:14s} {" ".join(pr):24s} click {r:+6.1f} dB  abs {a:6.1f} dBFS')
print('== DYNAMICS DISTORTION (THD on 50 Hz sine -6 dBFS)')
for plug,pr in [('XazaComp',['threshold=-20','ratio=4','attack=0.1','release=10']),('XazaComp',['threshold=-20','ratio=4']),
                ('XazaMultiband',['thr1=-20','ratio1=4','attack=0.1','release=10']),('XazaTransient',['attack=100']),('XazaTransient',['sustain=100']),
                ('XazaDynEq',['f1=50','thr1=-30','range1=-12']),('XalzaLimiter',['input=6','ceiling=-1','release=1','autoRelease=0']),('XalzaLimiter',['input=6','ceiling=-1'])]:
    x,y,lat,m=run(plug,'sine50.wav',*pr); a,h=nonharm(y,50)
    print(f'{plug:14s} {" ".join(pr):50s} THD {h:6.1f} dBc  other {a:6.1f}')
print('== DE-ESS split: response at max reduction (noise, out/in spectrum)')
from scipy.signal import welch
for pr in (['threshold=-60','range=24'],['threshold=-60','range=24','mode=1'],['threshold=-60','range=6']):
    x,y,lat,m=run('XazaDeEss','noise.wav',*pr); f,Px=welch(x[:,0],fs,nperseg=8192); f,Py=welch(y[:,0],fs,nperseg=8192)
    r=10*np.log10(Py/Px); s=' '.join(f'{hz}:{r[np.argmin(abs(f-hz))]:+.1f}' for hz in (1000,3000,4500,5500,6500,8000,12000))
    print(pr,s)
print('== SPECTRA default on noise: response deviation & residual')
for pr in ([],['depth=100','sharpness=100']):
    x,y,lat,m=run('XazaSpectra','noise.wav',*pr); xa,ya=align(x,y,lat)
    print(pr,'residual vs input',f'{rms(ya-xa)-rms(xa):+.1f} dB')
print('== METERS (PluginBase output meter, EQ neutral)')
x,y,lat,m=run('XazaEq','ebu1k.wav'); print('EBU 1k -23 LUFS ->', m)
for f in (997,1000,5000,11025,12000,19000):
    x,y,lat,m=run('XazaEq',f'tp{f}.wav'); print(f'TP {f}Hz true {tp(x[fs:]):+.2f}  meter {m[1]:+.2f}')
x,y,lat,m=run('XazaEq','isp.wav'); print(f'ISP fs/4 true {tp(x[100:]):+.2f} meter {m[1]:+.2f}')
