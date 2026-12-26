import numpy as np,wave
SR=44100
def load(n):
    w=wave.open(n+'.wav');return np.frombuffer(w.readframes(-1),np.int16)/32768.
def track(x,t0,t1,cyl,lo,hi,hop=.05,N=8192,maxf=1400,third=False):
    """best rpm path through a segment, by how well engine-cycle harmonics line up"""
    ts=np.arange(t0,t1,hop);R=np.exp(np.linspace(np.log(lo),np.log(hi),420));fr=np.fft.rfftfreq(N*4,1/SR);sc=[]
    for t in ts:
        i=int(t*SR)-N//2;y=x[max(0,i):i+N];y=np.pad(y,(0,N-len(y)))*np.hanning(N);S=np.log(np.abs(np.fft.rfft(y,N*4))+1e-4)
        S=S[:int(maxf*2/ (SR/(N*4)))];k=np.ones(601)/601;S=S-np.convolve(np.pad(S,300,mode='edge'),k,'valid');S=np.clip(S,-1,4)
        r=[]
        for rp in R:
            f0=rp/120;K=int(min(maxf/f0,cyl*6));h=np.arange(1,K+1);ix=(h*f0/fr[1]).round().astype(int);mid=((h-.5)*f0/fr[1]).round().astype(int)
            w=np.where(h%cyl==0,4.,np.where(h%(cyl//2)==0,2.,1.));w=np.where(h%3==0,w*2.5,.0) if third else w;r.append(((S[ix]*w).sum()/w.sum())-.5*S[mid].mean())
        sc.append(r)
    sc=np.array(sc);D=np.zeros_like(sc);B=np.zeros(sc.shape,int);D[0]=sc[0];n=len(R)
    j=np.arange(n);J=np.arange(-14,15)
    for a in range(1,len(ts)):
        c=np.stack([np.where((j+q>=0)&(j+q<n),D[a-1][np.clip(j+q,0,n-1)],-1e9)-.012*abs(q) for q in J]);b=c.argmax(0);D[a]=sc[a]+c[b,j];B[a]=np.clip(j+J[b],0,n-1)
    p=[D[-1].argmax()]
    for a in range(len(ts)-1,0,-1):p.append(B[a][p[-1]])
    return ts,R[np.array(p[::-1])],sc.max(1)
