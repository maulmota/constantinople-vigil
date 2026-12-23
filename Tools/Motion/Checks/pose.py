"""Scan grip positions of a one-handed haft for comfortable arms."""
import sys;sys.path.insert(0,'.')
from act import *
import fighters.martim as M
def scan(chest,hip,pel,target,grid,label):
    res=[]
    for R in grid:
        v=np.asarray(target)-R;L=np.linalg.norm(v)
        st=dict(M.READY,hip=hip,pel=pel,chest=chest,R=tuple(R),Rw=(np.degrees(np.arctan2(v[0],v[2])),np.degrees(np.arcsin(v[1]/L)),0))
        a=Act(M.W,'x',st,seconds=.05);d=a.solve()
        c=d.proof
        res.append((c['flex_r'][0]/55+c['side_r'][0]/30+c['twist_r'][0]/90+c['reach_r'][0]*50,R,c,d,L-1.74))
    res.sort(key=lambda x:x[0])
    print(label)
    for r in res[:8]:
        S=r[3].pos['upperarm_r'][0]
        print(f"  {r[0]:.2f} R {np.round(r[1],2)} flex {r[3].wrist['r']['flex'][0]:.0f} side {r[3].wrist['r']['side'][0]:.0f} tw {r[3].wrist['r']['twist'][0]:.0f} elb {(r[3].pos['lowerarm_r'][0]-S).round(2)} S {S.round(2)} slide {r[4]:.2f}")
G=lambda xs,ys,zs:[np.array([x,y,z]) for x in xs for y in ys for z in zs]
scan((-26,10,0),(-.02,.885,-.02),(-22,4,0),(-.05,1.2,2.2),G((-.38,-.32,-.26),(.9,.97,1.04,1.11),(-.05,.05,.15,.25)),'ready')
scan((38,15,3),(.035,.815,.10),(20,9,1),(0,1.15,2.7),G((-.2,-.12,-.04),(.97,1.05,1.13,1.21),(.65,.75,.85)),'contact')
