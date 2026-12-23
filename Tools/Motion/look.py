"""Quick looks while authoring.

    from look import *
    show(film, {'name': act, ...}, 'Checks/x.jpg', views=(180,90,20), n=8)

`act` can be an Act or a posed Doll. Attacks sample contact and the end of the
active window. Labels carry milliseconds.
"""
from film import *
from act import *

def slide_offset(act,d):
    """Where the haft sits in the right fist after it slides."""
    h=act.who.hold['r']
    if act.kind!='martim' or getattr(d,'prop',None):return None
    return h.offset+d.lean['r'][:,:,1]*act.slide[:,None]

def moments(act,n):
    end=act.end
    if act.w is not None:
        c,e=act.w,act.w+act.a
        q=np.r_[np.linspace(0,c,max(3,n//2)),np.linspace(c,e,max(2,n//5+1)),np.linspace(e,end,max(3,n-n//2-n//5+1))]
        q=np.unique(np.round(q,4))
        tag=[f'{x*1000:.0f}'+(' HIT' if abs(x-c)<.002 else '') for x in q]
    else:
        q=np.linspace(0,end,n,endpoint=not act.loop)
        tag=[f'{x*1000:.0f}' for x in q]
    return q,tag

def rows_for(film,name,act,n=8,views=(180,90,20),times=None,**kw):
    if isinstance(act,Act):
        d=getattr(act,'d',None) or act.solve()
        q,tag=moments(act,n)
        shift=slide_offset(act,d) if hasattr(act,'slide') else None
    else:
        d=act
        q=np.linspace(0,d.t[-1],n,endpoint=not d.loop)
        tag=[f'{x*1000:.0f}' for x in q]
        shift=None
    if times is not None:q=np.asarray(times);tag=[f'{x*1000:.0f}' for x in q]
    ids=np.array([np.argmin(np.abs(d.t-x)) for x in q])
    fr=film.frames(d,ids,name,shift)
    return [dict(name=name,frames=fr,labels=tag,view=float(v),**kw) for v in views]

def show(film,acts,out,*,n=8,views=(180,90,20),size=(230,320),samples=6,**kw):
    rows=[]
    for name,a in acts.items():rows+=rows_for(film,name,a,n,views,**kw)
    render(film,rows,out,size,samples)

def poses(film,acts,out,*,views=(180,90,25,-60),size=(300,400),samples=8,t=0.,**kw):
    """One pose per row, one view per column. For stances and grips."""
    rows=[]
    for name,a in acts.items():
        r=rows_for(film,name,a,1,(0,),times=[t],**kw)[0]
        r.update(frames=np.repeat(r['frames'],len(views),0),labels=[f'{v:.0f} deg' for v in views],view=[float(v) for v in views])
        rows.append(r)
    render(film,rows,out,size,samples)

def report(act):
    d=act.d
    p={k:round(float(v.max()),2) for k,v in d.proof.items() if v.max()>.0005}
    print(act.name,' '.join(f'{k}={v}' for k,v in p.items() if not k.endswith('miss')),flush=True)
