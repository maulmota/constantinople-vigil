import sys;sys.path.insert(0,'.')
from look import *
import fighters.martim as M
f=Film('martim')
names=sys.argv[1].split(',')
acts={}
for n in names:
    a=M.acts[n];d=a.solve();report(a);acts[n]=a
    if a.hit:
        i=(d.t>=a.w-1e-6)&(d.t<=a.w+a.a+1e-6)
        print('  slide',a.slide.min().round(3),a.slide.max().round(3),'at hit',a.slide[i][0].round(3),'butt low',(a.grip+a.frame[:,:,1]*(-.86+a.slide[:,None]))[:,1].min().round(3))
show(f,acts,sys.argv[2] if len(sys.argv)>2 else 'Checks/m3.jpg',n=10,views=(180,60,-70),size=(240,300),distance=4.2)
