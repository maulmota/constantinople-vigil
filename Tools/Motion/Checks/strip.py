"""strip.py fighter out.jpg name,name [views] [n] [distance]

Proof lines and a film strip of authored actions. A line lists every joint
that leaves its comfortable range, with the worst value and its time in ms.
"""
import sys,importlib;sys.path.insert(0,'.')
from look import *

RANGE=dict(flex=(-60,55),side=(-38,28),twist=(-105,92))

def faults(d):
    bad=[]
    for s,w in getattr(d,'wrist',{}).items():
        for q,(lo,hi) in RANGE.items():
            v=w[q];over=np.maximum(lo-v,v-hi)
            if over.max()>3:bad.append(f"{q}_{s} {v[over.argmax()]:.0f}@{d.t[over.argmax()]*1000:.0f}")
        r_=d.proof['reach_'+s]
        if r_.max()>.004:bad.append(f"MISS_{s} {r_.max()*100:.1f}cm@{d.t[r_.argmax()]*1000:.0f}")
    return bad

def main():
    who,out,names=sys.argv[1],sys.argv[2],sys.argv[3].split(',')
    views=[float(x) for x in (sys.argv[4] if len(sys.argv)>4 else '180,60,-70').split(',')]
    n=int(sys.argv[5]) if len(sys.argv)>5 else 10
    M=importlib.import_module('fighters.'+who)
    if out=='all':
        # One third of the list per run lets three runs share the work.
        names=list(M.acts)
        if '/' in sys.argv[3]:
            i,m=[int(x) for x in sys.argv[3].split('/')];names=names[i::m]
    acts={}
    for k in names:
        a=M.acts[k]() if callable(M.acts[k]) else M.acts[k]
        d=a.solve() if isinstance(a,Act) else a
        acts[k]=a
        extra=f"slide {a.slide.min():.2f}..{a.slide.max():.2f}" if hasattr(a,'slide') and np.ptp(a.slide)>0 else ''
        low=min(d.pos['ball_'+s][:,1].min() for s in 'lr')
        print(k,'|',', '.join(faults(d)) or 'arms ok','|',extra,'| hip %.2f..%.2f floor %.3f'%(d.pos['pelvis'][:,1].min(),d.pos['pelvis'][:,1].max(),low),flush=True)
    if out=='all':return
    f=Film(M.W.kind)
    show(f,acts,out,n=n,views=views,size=(240,300),distance=float(sys.argv[6]) if len(sys.argv)>6 else 4.2)

if __name__=='__main__':main()
