import numpy as np, soundfile as sf, subprocess, re, sys
from scipy.signal import resample_poly, butter, sosfilt, welch
fs=48000; import os; S=os.environ.get('XAZA_SIG','/tmp/xaza-sig/'); B=os.environ.get('XAZA_MEASURE','/home/user/xalza-mastering/build/tests/')
def run(plug, sig, *params, block=512):
    exe=f'{B}M_{plug}'
    out=f'/tmp/xaza-out_{plug}.wav'
    r=subprocess.run([exe,S+sig,out,str(block),*params],capture_output=True,text=True)
    if r.returncode: print(r.stdout,r.stderr); raise SystemExit
    lat=int(re.search(r'latency (\d+)',r.stdout).group(1))
    m=re.search(r'lufsI (\S+) tpmax (\S+)',r.stdout)
    y,_=sf.read(out); x,_=sf.read(S+sig)
    return x,y,lat,(float(m.group(1)),float(m.group(2))) if m else None
def db(v): return 20*np.log10(max(v,1e-12))
def tp(y): return db(np.max(np.abs(resample_poly(y,16,1,axis=0))))
def sp(y): return db(np.max(np.abs(y)))
def rms(y): return db(np.sqrt(np.mean(y**2)))
def align(x,y,lat): 
    n=len(x)-lat; return x[:n], y[lat:lat+n]
def imp_resp(plug,*params):
    x,y,lat,_=run(plug,'imp.wav',*params)
    meas=int(np.argmax(np.abs(y[:,0])))-2000
    H=np.fft.rfft(y[:,0],1<<16)/0.25; f=np.fft.rfftfreq(1<<16,1/fs)
    band=(f>20)&(f<20000); mag=20*np.log10(np.abs(H[band])+1e-12)
    return lat,meas,mag.min(),mag.max(),f[band],mag
def resp_at(f,mag,hz): return mag[np.argmin(np.abs(f-hz))]
def nonharm(y,f0,skip=fs//2):
    # energy not at harmonics of f0 (aliasing+noise) vs total, dB
    from scipy.signal.windows import blackmanharris; seg=y[skip:skip+32768,0]*blackmanharris(32768); P=np.abs(np.fft.rfft(seg))**2; fr=np.fft.rfftfreq(32768,1/fs)
    mask=np.zeros_like(P,bool)
    for h in range(1,int(24000/f0)+1): mask|=np.abs(fr-h*f0)<40
    harm=P[mask]; fund=P[np.abs(fr-f0)<40].sum()
    return 10*np.log10(P[~mask].sum()/fund+1e-30), 10*np.log10((harm.sum()-fund)/fund+1e-30)
def click(y, at, lo=4000):
    # HF energy burst around a step vs steady HF level (dB)
    h=sosfilt(butter(4,lo,'high',fs=fs,output='sos'),y[:,0])
    w=480; a=np.sqrt(np.mean(h[at-w:at+3*w]**2)); b=np.sqrt(np.mean(h[at-20*w:at-4*w]**2))
    return db(a)-db(b), db(a)
