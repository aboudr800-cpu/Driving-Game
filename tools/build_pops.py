"""Cuts single backfires out of the Audi R8 recording in CREDITS.md (457733.wav, mono 44.1 kHz) into pops/."""
from track import *
x=load('r8');h=220;X=np.diff(x,prepend=0);e=np.array([np.sqrt((X[i:i+h]**2).mean()) for i in range(0,len(x)-h,h)])
b=np.array([np.median(e[max(0,i-50):i+50]) for i in range(len(e))])+1e-4;r=e/b
hits=[i for i in range(20,len(r)-60) if r[i]>7 and r[i]==r[i-8:i+9].max() and 58<i*h/SR<122]
out=[]
for i in hits:
    s=i*h;k=np.arange(s-400,s+400);on=k[np.argmax(np.abs(X[k])>.35*np.abs(X[k]).max())]-60 # just before the crack
    n=int(.17*SR);y=x[on:on+n].copy();later=[j for j in hits if on+2200<j*h<on+n]
    if later:n=max(int(.075*SR),later[0]*h-on-500);y=y[:n]
    F=np.fft.rfft(y,1<<14);f=np.fft.rfftfreq(1<<14,1/SR);y=np.fft.irfft(F/np.sqrt(1+(55/np.maximum(f,1))**4))[:n]
    t=np.arange(n)/SR;y*=np.minimum(1,t/.0006)*np.exp(-np.maximum(0,t-.03)/.045)*np.minimum(1,(t[-1]-t)/.012)
    p=np.abs(y).max();out.append((e[i]/b[i]*min(1,n/6000),i*h/SR,y/p))
out.sort(key=lambda o:-o[0])
for j,(q,t,y) in enumerate(out[:14]):
    y=np.interp(np.arange(0,len(y),SR/32000),np.arange(len(y)),y);w=wave.open(f'pops/{j:02}.wav','w');w.setparams((1,2,32000,0,'NONE',''));w.writeframes((y*.95*32767).astype('<i2').tobytes());w.close();print(f'{t:.2f}s x{q:.0f} {len(y)/32:.0f}ms',end='; ')
