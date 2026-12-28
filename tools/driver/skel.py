import numpy as np
# standing pose, game axes (x right, y up, z back); right side listed, the left mirrors it
J={'pelvis':(0,1.05,0),'spine':(0,1.16,0),'chest':(0,1.28,.01),'neck':(0,1.60,.04),'head':(0,1.70,.02)}
PAR={'pelvis':None,'spine':'pelvis','chest':'spine','neck':'chest','head':'neck'}
END={'pelvis':(0,1.16,0),'spine':(0,1.28,.01),'chest':(0,1.58,.03),'neck':(0,1.70,.02),'head':(0,1.90,0)}
arm=[('clav',(.03,1.55,.05),'chest'),('uarm',(.178,1.53,.055),'clav'),('farm',(.254,1.27,.038),'uarm'),('twist',(.2885,1.134,-.017),'farm'),('hand',(.323,.998,-.0685),'twist'),
('t1',(.303,.965,-0.0905),'hand'),('t2',(.278,.930,-0.1005),'t1'),('t3',(.263,.899,-0.1055),'t2'),
('i1',(.312,.912,-0.1055),'hand'),('i2',(.300,.866,-0.1115),'i1'),('i3',(.291,.842,-0.1125),'i2'),
('m1',(.322,.912,-0.0925),'hand'),('m2',(.311,.863,-0.0955),'m1'),('m3',(.303,.836,-0.0950),'m2'),
('r1',(.328,.912,-0.0755),'hand'),('r2',(.320,.866,-0.0765),'r1'),('r3',(.312,.839,-0.0765),'r2'),
('p1',(.333,.912,-0.0585),'hand'),('p2',(.325,.872,-0.0565),'p1'),('p3',(.318,.850,-0.0550),'p2'),
('thigh',(.092,1.01,.0),'pelvis'),('shin',(.131,.53,.025),'thigh'),('foot',(.152,.115,.05),'shin')]
tip={'clav':'uarm','uarm':'farm','farm':'twist','twist':'hand','hand':(.323,.915,-0.0845),'t1':'t2','t2':'t3','t3':(.253,.878,-0.1085),'i1':'i2','i2':'i3','i3':(.283,.820,-0.1115),'m1':'m2','m2':'m3','m3':(.291,.810,-0.0925),'r1':'r2','r2':'r3','r3':(.298,.810,-0.0725),'p1':'p2','p2':'p3','p3':(.311,.831,-0.0545),'thigh':'shin','shin':'foot','foot':(.157,.03,-.13)}
A={n:p for n,p,_ in arm}
for s,k in(('R',1),('L',-1)):
    f=lambda p:(p[0]*k,p[1],p[2])
    for n,p,q in arm:
        J[n+s]=f(p);PAR[n+s]=q+s if q in A else q;t=tip[n];END[n+s]=f(A[t] if isinstance(t,str) else t)
NAMES=list(J);J={k:np.array(v,float) for k,v in J.items()};END={k:np.array(v,float) for k,v in END.items()}
