"""export.py fighter [clip,clip] [--jobs 6]

Solve every action of a fighter and write out/<fighter>/clips.glb, clips.json
and proof.json. With named clips it only checks those and writes nothing.
prepare.mjs reads the bundle after all older ones, so these clips win.

Tracks: every joint the solver turned, the hips, and V_P_primary (V_P_flask in
a drink) relative to its hand, so a haft can slide, lean and stay where it was
planted. Marks carry contact, loop, loopStart, travel, speed and footfalls.
"""
import sys,os,time,importlib,warnings
from pathlib import Path
from multiprocessing import Pool
STUDIO=Path(__file__).resolve().parent
if str(STUDIO) not in sys.path:sys.path.insert(0,str(STUDIO))
for k in ('OPENBLAS_NUM_THREADS','OMP_NUM_THREADS','MKL_NUM_THREADS'):os.environ.setdefault(k,'1')
from act import *
from weapons import handposes

def weapon(a,d,who):
    """Position and rotation of the primary prop in its hand, or None when rigid."""
    side=who.main
    if 'primary' in getattr(d,'prop',{}):
        T,R=d.prop['primary'];H=d.world['hand_'+side]
        return mv(tr(H),T-d.pos['hand_'+side]),tr(H)@R
    h=who.hold.get(side)
    if h is None or side not in getattr(d,'lean',{}):return None
    R=d.lean[side]
    s=getattr(a,'slide',None)
    T=np.broadcast_to(h.offset,(d.n,3)).copy()
    if s is not None:T=T+R[:,:,1]*np.asarray(s)[:,None]
    return T,R

def solve(job):
    who,name=job
    warnings.filterwarnings('ignore')
    M=importlib.import_module('fighters.'+who)
    W=M.W
    a=M.acts[name]
    a=a() if callable(a) else a
    d=a.solve() if isinstance(a,Act) else a
    from strip import faults
    marks=dict(getattr(a,'marks',None) or d.marks)
    loc={k:np.asarray(v) for k,v in d.loc.items() if k not in handposes()}
    if name=='flask':
        # The engine closes the drinking hand. The other one keeps its grip.
        loc.update({k:d.m(qmat(q)) for k,q in W.fingers.items() if k.endswith('_l')})
    trans={k:np.asarray(v) for k,v in d.trans.items()}
    props={}
    p=weapon(a,d,W)
    if p is not None:props['V_P_primary']=(p[0],p[1]@W.hold[W.main].Q.T@W.fixed[W.main])
    if 'flask' in getattr(d,'prop',{}):
        T,R=d.prop['flask'];H=d.world['hand_r']
        props['V_P_flask']=(mv(tr(H),T-d.pos['hand_r']),tr(H)@R)
    proof=dict(faults=faults(d),hip=[round(float(v),3) for v in (d.pos['pelvis'][:,1].min(),d.pos['pelvis'][:,1].max())])
    if getattr(a,'hit',None):
        T,R=p;side=W.main
        tip=d.pos['hand_'+side]+mv(d.world['hand_'+side],T+R[:,:,1]*a.hit['tip'])
        q=a.hit['target'](d.t) if callable(a.hit['target']) else np.broadcast_to(a.hit['target'],(d.n,3))
        live=(d.t>=a.hit['t0']-1e-6)&(d.t<=a.hit['t1']+1e-6)
        if not a.hit['slides']:q=q+(tip-q)*[0,0,0]
        proof['tip_mm']=round(float(norm(tip-q)[live].max()*1000),3)
    return name,d.t,loc,trans,props,marks,proof

class Bundle(Writer):
    def __init__(self,kind,extra):
        super().__init__(rig(kind),animation=True)
        self.joints=list(self.joints)
        for k in extra:
            self.joints.append(k)
            self.doc['nodes'].append(dict(name=k))
            self.doc['scenes'][0]['nodes'].append(len(self.doc['nodes'])-1)

def short(t,v,tol):
    """Drop keys that a straight line between neighbours already explains."""
    keep=[0];i=0;n=len(t)
    while i<n-1:
        j=i+1
        while j+1<n and j+1-i<=12:
            f=((t[i+1:j+1]-t[i])/(t[j+1]-t[i]))[:,None]
            if np.max(np.abs(v[i]*(1-f)+v[j+1]*f-v[i+1:j+1]))>tol:break
            j+=1
        keep.append(j);i=j
    return np.array(keep)

def add(w,name,t,loc,trans,props):
    ch,sm=[],[]
    def track(bone,v,path,tol):
        v=np.asarray(v,float)
        if np.max(np.abs(v-v[:1]))<1e-7:tm,v=t[:1],v[:1]
        else:
            k=short(t,v,tol);tm,v=t[k],v[k]
        ch.append(dict(sampler=len(sm),target=dict(node=w.joints.index(bone),path=path)))
        sm.append(dict(input=w.acc(tm,cache=True),output=w.acc(v,cache=True)))
    for b,R in loc.items():
        if np.max(np.abs(R-I))>1e-6:track(b,qtrack(R),'rotation',.00025)
    for b,T in trans.items():track(b,T,'translation',.0002)
    for b,(T,R) in props.items():
        track(b,T,'translation',.0002);track(b,qtrack(R),'rotation',.00012)
    w.add('animations',dict(name=name,channels=ch,samplers=sm))

def main():
    who=sys.argv[1]
    jobs=int(sys.argv[sys.argv.index('--jobs')+1]) if '--jobs' in sys.argv else 6
    names=[x for x in sys.argv[2:] if not x.startswith('--') and not x.isdigit()]
    M=importlib.import_module('fighters.'+who)
    same={}
    for k,a in M.acts.items():same.setdefault(id(a),[]).append(k)
    todo=[v[0] for v in same.values()]
    if names:
        want=set(names[0].split(','));todo=[v[0] for v in same.values() if set(v)&want]
    start=time.time()
    with Pool(jobs) as pool:got=list(pool.imap_unordered(solve,[(who,k) for k in todo],chunksize=1))
    alias={v[0]:v for v in same.values()}
    for g in sorted(got,key=lambda g:g[0]):
        if g[6]['faults']:print(f"{g[0]}: {', '.join(g[6]['faults'])}")
    tips={g[0]:g[6]['tip_mm'] for g in got if 'tip_mm' in g[6]}
    print('tip error mm',tips)
    assert all(v<.5 for v in tips.values()),'A weapon misses its mark'
    if names:print('Checked only. A full run writes the bundle.');return
    extra=sorted({k for g in got for k in g[4]})
    w=Bundle(M.W.kind,extra);marks={};proof={}
    for name,t,loc,trans,props,m,p in sorted(got,key=lambda g:g[0]):
        for k in alias[name]:
            add(w,k,t,loc,trans,props);marks[k]=m
        proof[name]=p
    folder=STUDIO/'out'/who
    size=w.save(folder/'clips.glb')
    write(folder/'clips.json',dict(clips=marks))
    write(folder/'proof.json',proof)
    print(f'{who}: {len(marks)} clips, {size/1e6:.1f} MB, {time.time()-start:.0f} s')

if __name__=='__main__':
    sys.path.insert(0,str(STUDIO/'Checks'))
    main()
