"""Turns recordings of revving engines into steady loops at known engine speeds.

Needs numpy, and mono 44.1 kHz WAVs of the recordings listed in CREDITS.md in the
working directory, named after the keys in PLAN (m3a = 415276, m3b = 415275, m4s = 335345,
lp670 = 112075, srt = 760645, hp1700 = 213665, holden = 177184). Writes loops/<car>-<rpm>.wav.
"""
from track import *
from multiprocessing import Pool
# car, [(source, t0,t1, cyl, lo,hi, N, [target rpms], seconds)]
PLAN={
'm4':[('m4s',9.5,16,6,850,1000,16384,[923],2.2),('m3b',45.5,49.5,6,1000,6200,8192,[3300],.5),('m3b',.5,4.2,6,1000,5000,8192,[1500],.6),('m3a',78,85.4,6,2900,7400,8192,[4100,5000,5900,6800],1.0)],
'svj':[('lp670',5.5,9,12,1000,1250,16384,[1150],2.2),('lp670',20.6,22,12,1300,1500,8192,[1360],.9),('lp670',36.4,41.6,12,1900,3000,8192,[2340,2778],.6),('lp670',48.4,51.6,12,2600,4600,8192,[3450,4220],.35)],
'trackhawk':[('srt',41,46.5,8,730,860,16384,[785],2.2),('srt',63,71,8,650,4000,16384,[1500,2200],.8),('hp1700',2,13.5,8,3000,7500,8192,[3650],.9),('holden',65,71,8,4000,7000,8192,[4570,6200],1.0),('holden',95.8,102.8,8,3800,7400,8192,[5450],.9)],
}
def one(j):
    car,(n,a,b,cyl,lo,hi,N,targets,sec)=j;x=load(n);t,p,_=track(x,a,b,cyl,lo,hi,hop=.04,N=N,third=n=='lp670');w=7;p=np.convolve(np.pad(p,w//2,mode='edge'),np.ones(w)/w,'valid');out=[]
    for T in targets:
        up=np.gradient(p,t);cost=np.abs(p/T-1)+(up<-50)*.5+((t-a<sec/2)|(b-t<sec/2))*.3
        c=t[cost.argmin()];s0,s1=max(a,c-sec/2),min(b,c+sec/2);q=np.arange(int(s0*SR),int(s1*SR));tq=q/SR;rp=np.interp(tq,t,p)
        ph=np.cumsum(rp/120/SR);ref=float(rp.mean());cyc=int(ph[-1]);P=1<<int(np.ceil(np.log2(SR*120/ref)))
        y=x[q].copy();y=y/np.sqrt(np.convolve(y**2,np.ones(4001)/4001,'same')+1e-9)
        z=np.interp(np.interp(np.arange(cyc*P)/P,ph,np.arange(len(q))),np.arange(len(q)),y) # now a constant P samples per engine cycle
        out.append((car,ref,n,c,analyse(z,P,cyc,ref)))
    return out

def analyse(z,P,cyc,ref):
    """Typical strength of every engine harmonic, and of the noise between them. Medians over time drop voices and knocks."""
    m=min(6,cyc);w=np.hanning(m*P+1)[:-1];X=np.array([np.fft.rfft(z[k*P:(k+m)*P]*w) for k in range(0,cyc-m+1)])/w.sum()
    K=min(int(12500/(ref/120)),(X.shape[1]-m)//m);k=np.arange(1,K)
    A=np.median(np.abs(X[:,k*m]),0);N=np.median(np.abs(X[:,k*m+m//2]),0);N=np.convolve(np.pad(N,4,mode='edge'),np.ones(9)/9,'valid')
    A=np.sqrt(np.maximum(A**2-N**2,0));phase=np.angle(X[:,k*m].sum(0))
    return k*ref/120,A,N*np.sqrt(m/1.5),phase

def loop(ref,A,N,phase,seed,rate=32000,seconds=2.4,wander=1):
    """A long, seamless loop with natural cycle-to-cycle variation that never audibly repeats."""
    g=np.random.default_rng(seed);C=round(seconds*ref/120);L=round(C*120/ref*rate);K=min(len(A),int((rate/2-600)/(ref/120)));B=L//2+1
    H=np.zeros(B,complex);J=max(2,int(7*seconds))  # sidebands up to 7 Hz either side
    for i in range(K):
        c=(i+1)*C;H[c]+=A[i]*np.exp(1j*phase[i]);r=(.05+.13*min(1,i/60))*wander # higher harmonics wander more
        for j in range(1,min(J,C//2)):
            u=(g.normal()+1j*g.normal())*A[i]*r/np.sqrt(J)/(1+j/8)
            H[c+j]+=u*np.exp(1j*phase[i]);H[c-j]+=np.conj(u)*np.exp(1j*phase[i])
    y=np.fft.irfft(H,L)*L
    f=np.arange(B)*rate/L;e=np.interp(f,np.arange(1,K+1)*ref/120,N[:K],right=0);e[f>rate/2-600]=0
    v=np.fft.irfft(e*(g.normal(size=B)+1j*g.normal(size=B))/np.sqrt(C),L)*L
    env=np.abs(y);W=max(8,int(rate*.0015));env=np.convolve(np.pad(env,W,mode='wrap'),np.ones(W)/W,'same')[W:-W];y=y+v*(.55+.45*env/env.mean())
    F=np.fft.rfft(y);F*=1/np.sqrt(1+(28/np.maximum(f,1))**6);y=np.fft.irfft(F,L);y*=.16/np.sqrt((y**2).mean())
    return np.tanh(y*1.1)/1.1,C

def higher(ref,A,N,T):
    """Estimate a faster engine speed: harmonics move up while the exhaust's own tone mostly stays put."""
    f=np.arange(1,len(A)+1)*ref/120;K=min(len(A),int(12500/(T/120)));ft=np.arange(1,K+1)*T/120
    W=25;s=lambda v:np.exp(np.convolve(np.pad(np.log(v+1e-7),W//2,mode='edge'),np.ones(W)/W,'valid'))
    E=s(A);keep=np.interp(ft,f,E)/E[:K];return A[:K]*keep**.6,np.interp(ft,f,N)

def svj(T,A):
    """Lean the older Lamborghini V12 towards the SVJ at speed: a clean howl on the 6th order that sharpens
    into a scream, with the 3rd, 9th, 12th and 18th behind it and the uneven in-between tones fading out."""
    s=np.clip((T-3000)/5000,0,1);k=np.arange(1,len(A)+1);o=k/2;peak=A.max()
    aim=np.full(len(A),-34.)-.12*o
    for q,d in {1.5:-19,3:-6,4.5:-13,6:0,7.5:-17,9:-7,10.5:-20,12:-4,15:-13,18:-8,21:-18,24:-13,27:-21,30:-17,36:-20,42:-24,48:-26}.items():
        if 2*q<=len(A):aim[int(2*q)-1]=d
    B=np.log(A+peak*1e-3);return np.exp(B*(1-.75*s)+(np.log(peak)+aim*np.log(10)/20)*.75*s)

def overrun(A,N):
    """Slowing down: less treble, and the firing pulses turn uneven, which is the burble."""
    k=np.arange(1,len(A)+1);W=9;E=np.convolve(np.pad(A,W//2,mode='edge'),np.ones(W)/W,'valid')
    return (A*.62+E*.38*(k%6!=0))/(1+(k/60)**1.2),N*.6

EXTRA={'svj':[5300,6500,7700,8600],'m4':[2350]} # speeds without a clean recording
QUIET={'holden':.45,'hp1700':.6,'m3b':.6,'m3a':.75,'lp670':.35} # background noise in each recording, turned down

def save(name,yc,rate,tail=''):
    y,C=yc;w=wave.open(f'loops/{name}-{C}{tail}.wav','w');w.setparams((1,2,rate,0,'NONE',''));w.writeframes((np.clip(y,-1,1)*32767).astype('<i2').tobytes());w.close()

if __name__=='__main__':
    R=sorted((r for rs in Pool(4).map(one,[(c,s) for c in PLAN for s in PLAN[c]]) for r in rs),key=lambda r:(r[0],r[1]))
    for car in PLAN:
        rows=[r for r in R if r[0]==car]
        common=max(rows,key=lambda r:len(r[4][3]))[4][3] # one set of phases per car, so neighbouring loops blend without cancelling
        items=[(ref,A,N*QUIET.get(n,1),f'{n} at {c:.1f}s') for _,ref,n,c,(f,A,N,_) in rows]
        for T in EXTRA.get(car,[]):
            ref,A,N,_=next((r for r in items if r[0]>T and r[3]!='estimated'),max((r for r in items if r[3]!='estimated'),key=lambda r:r[0]));items.append((T,*higher(ref,A,N,T),'estimated'))
        items.sort(key=lambda r:r[0])
        if car=='svj':items=[(ref,svj(ref,A),N,src) for ref,A,N,src in items]
        for i,(ref,A,N,src) in enumerate(items):
            print(car,round(ref),src);save(f'{car}-{round(ref)}',loop(ref,A,N,common,i+1),32000)
            save(f'{car}-{round(ref)}',loop(ref,*overrun(A,N),common,i+50,rate=22050,seconds=1.8,wander=2.2),22050,'-off')
