"""Turns recordings of revving engines into steady loops at known engine speeds.

Needs numpy, and mono 44.1 kHz WAVs of the recordings listed in CREDITS.md in the
working directory, named after the keys in PLAN (m3a = 415276, m3b = 415275, m4s = 335345,
f456 = 18771, srt = 760645, hp1700 = 213665, holden = 177184). Writes loops/<car>-<rpm>.wav.
"""
from track import *
import json,subprocess,sys
from multiprocessing import Pool
# car, [(source, t0,t1, cyl, lo,hi, N, [target rpms], seconds)]
PLAN={
'm4':[('m4s',9.5,16,6,850,1000,16384,[923],2.2),('m3b',45.5,49.5,6,1000,6200,8192,[2450,3300],.5),('m3b',.5,4.2,6,1000,5000,8192,[1500],.6),('m3a',78,85.4,6,2900,7400,8192,[4100,5000,5900,6800],1.0)],
'svj':[('f456',4,13,12,930,1050,16384,[987],2.2),('f456',17,25.3,12,1400,5200,8192,[1950],.8),('f456',28.3,32.3,12,2000,5000,8192,[2700,3400,4300],.7)],
'trackhawk':[('srt',41,46.5,8,730,860,16384,[785],2.2),('srt',63,71,8,650,4000,16384,[1500,2200],.8),('hp1700',2,13.5,8,3000,7500,8192,[3650],.9),('holden',65,71,8,4000,7000,8192,[4570,6200],1.0),('holden',95.8,102.8,8,3800,7400,8192,[5450],.9)],
}
def one(j):
    car,(n,a,b,cyl,lo,hi,N,targets,sec)=j;x=load(n);t,p,_=track(x,a,b,cyl,lo,hi,hop=.04,N=N);w=7;p=np.convolve(np.pad(p,w//2,mode='edge'),np.ones(w)/w,'valid');out=[]
    for T in targets:
        up=np.gradient(p,t); cost=np.abs(p/T-1)+(up<-50)*.5+((t-a<sec/2)|(b-t<sec/2))*.3
        c=t[cost.argmin()];s0,s1=max(a,c-sec/2),min(b,c+sec/2);q=np.arange(int(s0*SR),int(s1*SR));tq=q/SR;rp=np.interp(tq,t,p)
        ph=np.cumsum(rp/120/SR);ref=float(rp.mean());cyc=int(ph[-1]);fade=max(3,int(cyc*.2));per=SR*120/ref
        y=x[q].copy();e=np.sqrt(np.convolve(y**2,np.ones(4001)/4001,'same')+1e-9);y=y/e # even loudness
        g=np.arange(int(cyc*per))/per;z=np.interp(np.interp(g,ph,np.arange(len(q))),np.arange(len(q)),y)
        L=round((cyc-fade)*per);F=len(z)-L;r=np.linspace(0,1,F);head=z[:F]*np.sqrt(r)+z[L:L+F]*np.sqrt(1-r);z=np.concatenate([head,z[F:L]])
        S=np.fft.rfft(z);f=np.fft.rfftfreq(len(z),1/SR);S*=1/np.sqrt(1+(28/np.maximum(f,1))**6);S[f>13500]=0;z=np.fft.irfft(S,len(z))
        z*=.16/np.sqrt((z**2).mean());z=np.tanh(z*1.2)/1.2
        # clarity: share of sound sitting on engine tones instead of between them
        P=np.abs(np.fft.rfft(z*np.hanning(len(z))))**2;f0=ref/120;k=f/f0;near=np.abs(k-np.round(k))<.22;m=(f>40)&(f<2500);cl=P[m&near].sum()/P[m].sum()
        nm=f'{car}-{round(ref)}';wv=wave.open(f'loops/{nm}.wav','w');wv.setparams((1,2,32000,0,'NONE',''));M=round(len(z)*32000/SR);zz=np.fft.irfft(np.fft.rfft(z)[:M//2+1],M)*M/len(z);wv.writeframes((np.clip(zz,-1,1)*32767).astype('<i2').tobytes());wv.close()
        out.append((car,round(ref),n,round(c,1),round(len(z)/SR,2),round(cl,2)))
    return out
if __name__=='__main__':
    R=[r for rs in Pool(4).map(one,[(c,s) for c in PLAN for s in PLAN[c]]) for r in rs]
    for r in R:print(*r)
    json.dump(R,open('loops/index.json','w'))
