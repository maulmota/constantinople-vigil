import sys;sys.path.insert(0,'.')
from look import *
from fighters.martim import *
f=Film('martim')
if 'p' in sys.argv[1]:
    acts={}
    for n,s in dict(ready=READY,rest=REST).items():
        a=Act(W,n,s,seconds=.1);a.solve();report(a);acts[n]=a;print(a.d.pos['spine_03'][0].round(3))
    poses(f,acts,'Checks/m2p.jpg',size=(260,360))
if 'g' in sys.argv[1]:
    import time
    acts={}
    for n in sys.argv[2].split(','):
        t=time.time();d=gait(W,n,CARRY);acts[n]=d;print(n,round(time.time()-t,1),{k:round(float(v.max()),1) for k,v in d.proof.items() if k[:4] in('flex','side','twis','reac')})
    show(f,acts,'Checks/m2g.jpg',views=(180,60),n=8,size=(200,280))
