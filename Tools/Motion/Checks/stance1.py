import sys;sys.path.insert(0,'.')
from look import *
w=Fighter('martim');w.rolls['r']=np.arange(-60,61,10.);w.plate='l'
w.fingers=manifest('toxotes')['gripPose']
A=dict(feet=((.10,.20,6),(-.15,-.24,-48)),hip=(-.02,.885,-.02),pel=(-22,4,0),chest=(-26,10,0),look=(0,2),
  R=(-.31,.98,.05),Rw=(2,6,0),L=(.13,1.10,.40),Lw=(18,-4,0))
B=dict(A,R=(-.36,1.00,-.02),L=(.18,1.10,.34),Lw=(35,-4,0))
C=dict(A,R=(-.33,1.55,.02),Rw=(3,-8,0))
f=Film('martim')
acts={}
for n,s in dict(low=A,mid=B,high=C).items():
    a=Act(w,n,s,seconds=.1);a.solve();report(a);acts[n]=a
poses(f,acts,'Checks/stance1.jpg')
