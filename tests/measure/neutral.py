from an import *
import numpy as np
def phase(plug,*params):
    x,y,lat,_=run(plug,'imp.wav',*params)
    meas=int(np.argmax(np.abs(y[:,0])))-2000
    h=y[2000:2000+32768,0]/0.25
    f=np.fft.rfftfreq(1<<16,1/fs); H=np.fft.rfft(h,1<<16)*np.exp(2j*np.pi*f*lat/fs); b=(f>20)&(f<20000)
    mag=20*np.log10(np.abs(H[b])+1e-12); ph=np.degrees(np.angle(H[b]))
    return lat,meas,mag.min(),mag.max(),np.max(np.abs(ph)),f[b],mag,ph
cases={
 'XazaEq':[],'XazaEq_bell':['g3=6','f3=1000','q3=1'],'XazaEq_hi16k':['g5=6','f5=16000'],
 'XazaComp':['threshold=0','ratio=1'],
 'XazaClip':['ceiling=0','drive=0'],'XazaClip_mix50':['ceiling=0','mix=50'],
 'XazaSat':['drive=0'],'XazaSat_mix50':['drive=0','mix=50'],
 'XazaStereo':[],'XazaMultiband':['ratio1=1','ratio2=1','ratio3=1','ratio4=1'],
 'XazaDynEq':['range1=0','range2=0','range3=0'],'XazaDeEss':['threshold=0'],
 'XazaTransient':[],'XazaMaster':['eqOn=0','compOn=0','widthOn=0','ceiling=0'],
 'XazaMaster_width':['eqOn=0','compOn=0','ceiling=0'],
 'XazaSpectra':['depth=0'],'XalzaLimiter':['ceiling=0'],
}
for k,p in cases.items():
    plug=k.split('_')[0]
    lat,meas,mn,mx,ph,f,mag,phs=phase(plug,*p)
    extra=''
    if k=='XazaEq_hi16k': extra=f' @16k {resp_at(f,mag,16000):.2f} @20k {resp_at(f,mag,20000):.2f}'
    if k=='XazaEq_bell': extra=f' @1k {resp_at(f,mag,1000):.2f} @707/1414 {resp_at(f,mag,707):.2f}/{resp_at(f,mag,1414):.2f}'
    print(f'{k:20s} lat {lat:5d} meas {meas:5d}  mag {mn:+.3f}..{mx:+.3f} dB  maxphase {ph:6.1f} deg{extra}')
