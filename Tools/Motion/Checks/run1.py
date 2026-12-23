import sys;sys.path.insert(0,'.')
from film import *
from arms import *
from gait import *
k='martim'
props=original_props(k)
def fighter(body,spear,shield,loop=True):
    d=body.doll(loop)
    for s,(g,f,key,ro) in {'r':(*spear,'primary',np.arange(-40,41,10.)),'l':(*shield,'secondary',None)}.items():
        h=Hold(k,s,props[key]['offset'],props[key]['rotation'])
        solve_arm(d,s,g,f,h,rolls=ro)
    for key,q in manifest('toxotes')['gripPose'].items():
        d.loc[key]=d.m(qmat(q))
    d.fk()
    print({a:round(float(v.max()),2) for a,v in d.proof.items()})
    return d
body=stride(takes.manny('MF_Unarmed_Jog_Fwd'),k,(0,1),speed=5.4,seconds=.60)
print(body.marks)
f=Film(k)
raw=body.doll(True)
for s in 'lr':free_arm(raw,body,s)
C=body.R['spine_03']
Cc=raw.pos['spine_03']
sw=carry_wrist(body,'r',(.3,.4,.45));sl=carry_wrist(body,'l',(.2,.3,.2))
yaw=euler(C)[:,0]
head=ry(yaw*.35)
g=Cc+mv(head,np.array([-.27,-.10,.14])+sw)
W=head@ry(4.)@rx(90-6.)
gl=Cc+mv(head,np.array([.22,.02,.30])+sl)
S=head@ry(38.)@rx(-4.)@rz(-6.)
d=fighter(body,(g,W),(gl,S))
ids=np.linspace(0,body.n-1,8,endpoint=False).round().astype(int)
rows=[]
a=f.frames(raw,ids);c=f.frames(d,ids)
for v in (180,60):
    rows.append(dict(name='raw',frames=a,labels=[str(i) for i in ids],view=v))
for v in (180,90,20):
    rows.append(dict(name='carry',frames=c,labels=[str(i) for i in ids],view=v))
render(f,rows,'Checks/run1.jpg',(230,320),6)
