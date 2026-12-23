"""Rigid articulated mechanism, analytic two-link contact and GLB bind change."""
from workshop import *
from score import state

class Pose:
    def __init__(self,r):
        self.r=r
        self.m={None:I}
        self.p={None:O}
        self.put('root')
    def put(self,k,spin=I,delta=O,world=None,at=None):
        parent=self.r.parents[k]
        f=self.m[parent]
        base=self.r.pivots[k]-self.r.pivots.get(parent,O)
        self.p[k]=self.p[parent]+f@(base+delta) if at is None else at
        self.m[k]=f@spin if world is None else world

def rigid_link(old,new):
    a,b,c=old;d,e,f=new
    reference=unit(np.cross(b-a,c-b))
    plane=unit(np.cross(e-d,f-e))
    return (frame(e-d,plane)@frame(b-a,reference).T,
            frame(f-e,plane)@frame(c-b,reference).T)

def limbs(body,k,s,p):
    step,roll=p.step.get(k,(O,0.))
    up,down=rigid_link(leg(s),leg(s,p.offset,step))
    body.put('thigh'+k,world=up)
    body.put('calf'+k,world=down)
    body.put('foot'+k,world=rx(roll))
    body.put('kneeCap'+k,world=I)
    body.put('skirt'+k,rot(p.heel+s*p.skirt*.72,0,-s*(3.*p.strain+abs(p.heel))))
    # The fingers and grip share a parent so no crossfade can pull them
    # apart. Solve back from the rotating knob to the wrist, elbow, shoulder.
    q=p.crank if s<0 else p.pawl
    twist=(10.1 if s<0 else -7.3)*sin(radians(q))-.28*p.roll
    lift=-.029*p.strain+s*.036*sin(radians(q))
    elbow=p.heel+s*(p.strain*8.1+3.8*sin(radians(q)))+p.roll*.66
    drive=.084*max(-p.strain,0.)
    aa=arm(s,q,twist,elbow,lift,drive)
    ru,rf=rigid_link(arm(s),aa)
    body.put('crank'+k,rz(q),drive*Y)
    body.put('hand'+k,rz(twist-q))
    body.put('upper'+k,ru,lift*Y)
    body.put('fore'+k,ru.T@rf)
    body.put('pendant'+k,world=rot(.42*p.pitch+p.heel,0,s*(12+p.strain*7.)-.68*p.roll))

def globe(body,p,name):
    # The spindle has its own load-bearing column. Winding turns the shoulder
    # cradle independently of the clock centre that owns the VFX.
    reaction=name in ('spawn','death','executed','stagger','staggered','hit_light','hit_heavy')
    follows=reaction
    center=body.p['thorax']+body.m['thorax']@(AXIS-CAGE) if follows else AXIS+p.offset
    sky=body.m['thorax'] if reaction else I
    body.put('armillary',world=sky,at=center)
    first,second=rigid_link(slide(),slide(p.slide))
    body.put('neckA',first)
    body.put('neckB',first.T@second)
    body.put('throat',delta=p.slide)
    body.put('mask',rot(p.face,p.look,-.37*p.roll))
    align=p.alignment
    # At totality the three normals are exactly +X. The outer yoke and
    # its cheek trunnions stay attached, the gimbal carrier remains vertical.
    for j,(yaw,tilt,spin) in enumerate(((3+.16*p.planet,MERIDIAN,0.),
                  (-42+.57*p.planet,23.+.38*p.tilt,-.28*p.planet),
                  (24-.67*p.planet,53.+p.tilt,.72*p.planet))):
        yaw=mix(yaw,90.,align)*(1.-p.nest)
        if j==0:body.put('circle0',rx(MERIDIAN)@ry(yaw))
        else:
            tilt=mix(tilt*(1.-align),MERIDIAN,p.nest)
            body.put('circle'+str(j),ry(yaw)@rx(tilt)@rz(spin))
    for label,side in [('sun',1),('moon',-1)]:
        angle=57.+p.planet+(180. if side<0 else 0.)
        elevation=side*mix(17.,-90.,p.eclipse)
        m=rx(MERIDIAN*p.nest)@rz(-angle)@rx(elevation)
        body.put(label+'Spindle',m)
        body.put(label,m.T@rx(MERIDIAN*p.nest)@rz(-.6*p.planet*side))
    body.put('occultor',ry(90-p.curtain),V(-.117*(1.-p.curtain/90),0.,-.024))
    start=center+sky@(body.r.pivots['drop']-AXIS)
    target=body.p['thorax']+body.m['thorax']@(RECEIVER-CAGE)
    d=p.drop/1.091
    delta=(target-start)*V(easy(4*d),d,easy(1.84*d))
    body.put('drop',ry(242*p.drop),at=start+delta)
    for j,angle in enumerate(p.stars):
        body.put('star'+str(j),ry(angle))
    for j in range(4):body.put('aperture'+str(j),ry((j-1.5)*19)@rx(p.gate))

def solve(r,name,n):
    p=state(name,n)
    b=Pose(r)
    b.put('underframe',delta=p.offset)
    b.put('pivot',ry(p.pivot))
    b.put('sled',delta=Z*p.draw)
    b.put('carriage',delta=Y*p.raise_heel)
    # A three-leaf accordion. Bearings are nested across X. One positive
    # fold refers to the same travel on all three leaves, not a mesh scale.
    b.put('heel',rx(p.fold-p.lift))
    b.put('finA',rx(10.7*easy((62.-p.fold)/44)))
    b.put('finB',rx(21.*easy((54.-p.fold)/51)-8.*easy((p.lift-12)/18)*easy((54.-p.fold)/51)))
    b.put('gate',rx(-2*p.fold))
    b.put('lancet',rx(2*p.fold))
    b.put('lens',rz(p.lens))
    b.put('ratchet',ry(p.gear))
    b.put('escapement',rz(p.anchor))
    b.put('thorax',rot(p.pitch,p.yaw,p.roll))
    for k,s in SIDES:limbs(b,k,s,p)
    globe(b,p,name)
    assert len(b.p)==len(r.bones)+1
    return b

def packed(r,ref,label,poses,loop=False):
    duration=(len(poses)-1)/60
    times=np.arange(len(poses),dtype=float)/60
    mark=dict(duration=round(duration,6),loop=loop)
    if label in ACTIONS:
        w,a,_=ACTIONS[label]
        mark.update(contact=round(w/60,6),activeEnd=round((w+a)/60,6))
    if label in ('walk','walk_f'):mark.update(speed=SPEED,travel=[0.,round(SPEED*duration,6)])
    W={None:np.broadcast_to(I,(len(poses),3,3))}
    T={None:np.broadcast_to(O,(len(poses),3))}
    tracks=[]
    for k in r.bones:
        parent=r.parents[k]
        W[k]=np.stack([b.m[k] for b in poses])@ref.m[k].T
        T[k]=np.stack([b.p[k] for b in poses])
        inverse=np.swapaxes(W[parent],1,2)
        delta=inverse@W[k]
        local=np.einsum('tij,tj->ti',inverse,T[k]-T[parent])
        if abs(delta-I).max()>1.e-7:
            q=Rotation.from_matrix(delta).as_quat()
            if q[0,3]<0:q=-q
            q[1:]*=np.cumprod(np.where(np.sum(q[1:]*q[:-1],axis=1)<0.,-1.,1.))[:,None]
            tracks.append((k,'rotation',q))
        if abs(local-(ref.p[k]-ref.p[parent])).max()>1.e-7:
            tracks.append((k,'translation',local))
    r.actions.append((label,mark,times,tracks))

def rebind(r,ref):
    # Build in a straight tool frame, deliver a folded, fully usable rest
    # mesh. No hidden geometry, unit scales and no node rest overrides.
    before=np.stack(list(r.pivots.values()))
    after=np.stack([ref.p[k] for k in r.bones])
    matrices=np.stack([ref.m[k] for k in r.bones])
    for group in r.parts.values():
        for i,(a,n,u,c,j,w,f) in enumerate(group):
            assert np.allclose(w[:,0],1.),'rigid binding required'
            ids=j[:,0]
            m=matrices[ids]
            v=np.einsum('vij,vj->vi',m,a-before[ids])+after[ids]
            g=np.einsum('vij,vj->vi',m,n)
            # Tight bends can average two diverging normal fans. Split just
            # those shading corners, retaining original positions and UVs.
            corners=v[f]
            normal=unit(np.cross(corners[:,1]-corners[:,0],corners[:,2]-corners[:,0]))
            sharp=(normal*g[f].sum(1)).sum(1)<=0
            if sharp.any():
                extra=f[sharp].ravel()
                f=f.copy()
                f[sharp]=np.arange(len(v),len(v)+len(extra)).reshape(-1,3)
                v,u,c,j,w=[np.concatenate((x,x[extra]),axis=0) for x in (v,u,c,j,w)]
                g=np.concatenate((g,np.repeat(normal[sharp],3,axis=0)))
            group[i]=(v,g,u,c,j,w,f)
    for slot in r.sockets.values():
        slot['offset']=(ref.m[slot['bone']]@slot['offset']).tolist()
    for k in r.bones:r.pivots[k]=ref.p[k]

def bake(r,still=False):
    ref=solve(r,'idle',0)
    if not still:
        suffix={'walk_f':'walk','stagger':'staggered'}
        for label in [*STATES,*ACTIONS]:
            if label in suffix:
                source=next(c for c in r.actions if c[0]==suffix[label])
                r.actions.append((label,*source[1:]))
                continue
            ticks,loop=STATES[label] if label in STATES else (sum(ACTIONS[label]),False)
            poses=[solve(r,label,n) for n in range(ticks+1)]
            packed(r,ref,label,poses,loop)
    rebind(r,ref)
