import numpy as np, soundfile as sf
fs=48000; rng=np.random.default_rng(1); D='/tmp/xaza-sig/'
def pink(n):
    w=rng.standard_normal(n); f=np.fft.rfft(w); k=np.arange(len(f)); k[0]=1; f/=np.sqrt(k); x=np.fft.irfft(f,n); return x/np.std(x)
def w(name,x): sf.write(D+name,x.astype(np.float32),fs,subtype='FLOAT')
n=65536; imp=np.zeros((n,2)); imp[2000,:]=0.25; w('imp.wav',imp)
N=fs*10
p=np.stack([pink(N),pink(N)],1)*0.1   # -20 dBFS rms
w('noise.wav',p)
# "music-like": pink + kicks + hats, stereo partially correlated
t=np.arange(N)/fs; m=0.7*pink(N)[:,None]+0.3*np.stack([pink(N),pink(N)],1)
kick=np.zeros(N)
for s in range(0,N,int(fs*0.5)):
    L=min(int(fs*0.25),N-s); tt=np.arange(L)/fs; kick[s:s+L]+=np.sin(2*np.pi*(50+120*np.exp(-tt*30))*tt)*np.exp(-tt*12)*3
hat=np.zeros(N)
for s in range(int(fs*0.25),N,int(fs*0.5)):
    L=min(2000,N-s); hat[s:s+L]+=rng.standard_normal(L)*np.exp(-np.arange(L)/300)*1.5
music=m*0.15+kick[:,None]*0.25+hat[:,None]*0.2
music/=np.max(np.abs(music)); w('music.wav',music*0.5)   # -6 dBFS peak
# intersample: fs/4 sine 45deg, sample peak = 0.5
isp=np.sin(2*np.pi*fs/4*t+np.pi/4)[:,None]*np.ones((1,2))*0.5/0.7071; w('isp.wav',isp[:fs*3])
for f in (1000,7000,15000):
    w(f'sine{f}.wav',np.sin(2*np.pi*f*t[:fs*3])[:,None]*np.ones((1,2))*0.5)
# sibilant test: pink at -30 + bursts of 7 kHz band noise
from scipy.signal import butter,sosfilt
sos=butter(4,[5500,9000],'bandpass',fs=fs,output='sos'); b=sosfilt(sos,pink(N))
env=(np.sin(2*np.pi*1.5*t)>0.6).astype(float); 
w('sib.wav',(np.stack([pink(N),pink(N)],1)*0.03+ (b/np.std(b)*0.15*env)[:,None]))

t=np.arange(fs*4)/fs
for f in (50,100): w(f'sine{f}.wav',np.sin(2*np.pi*f*t)[:,None]*np.ones((1,2))*0.5)
w('ebu1k.wav',np.sin(2*np.pi*1000*t)[:,None]*np.ones((1,2))*10**((-23+3.01-0.691+0.691)/20)*np.sqrt(2)/np.sqrt(2))
for f in (997,1000,5000,11025,12000,19000): w(f'tp{f}.wav',np.sin(2*np.pi*f*t[:fs*3]+0.3)[:,None]*np.ones((1,2))*0.5)
