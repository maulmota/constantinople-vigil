"""Comfortable arms for a fixed weapon path.

A wrist target leaves one freedom in an arm, the swivel of the elbow. A round
haft adds a second, the roll of the fist around it. Every frame scores a grid
of both against anatomy: wrist flexion and deviation, forearm twist, a relaxed
shoulder, and clearance from the trunk. A shortest path through time then
picks one continuous solution, so an elbow can never flip between frames.
"""
from body import *

J=54                    # elbow swivel samples
LIMIT=dict(flex=(-58.,52.),side=(-34.,22.),twist=(-92.,82.))

class Hold:
    """How one hand owns a prop. frame maps weapon axes into the hand."""
    def __init__(self,kind,side,offset,rotation):
        self.kind,self.side=kind,side
        self.offset=np.asarray(offset,float)
        self.Q=qmat(rotation) if np.asarray(rotation).shape==(4,) else np.asarray(rotation)
        # A round haft can lie across the palm. Degrees towards the thumb side
        # of the forearm, and away from it, that the fist lets it lean.
        self.tilt=(0.,0.)

    def hand(self,frame,roll=0.):
        """World rotation of the hand for a weapon frame with +Y along the haft."""
        return frame@ry(np.broadcast_to(roll,frame.shape[:-2]).astype(float))@self.Q.T

def anatomy(kind,side):
    """Hand axes in bind space: along the fingers, thumb side, out of the palm."""
    b=rig(kind).bind
    h=b['hand_'+side]
    along=unit(b['middle_01_'+side]-h)
    thumb=unit(project((b['index_01_'+side]-b['pinky_01_'+side])[None],along[None])[0])
    palm_=np.cross(along,thumb)*(1. if side=='l' else -1.)
    curl=b['middle_03_'+side]-b['middle_01_'+side]
    if palm_@curl<0:palm_=-palm_
    return along,thumb,palm_

def soft(x,lo,hi,slope):
    """Quadratic inside the range, much steeper outside."""
    mid=.5*(lo+hi)
    half=.5*(hi-lo)
    u=(x-mid)/half
    return u*u*.35+slope*np.maximum(0.,np.abs(u)-1.)**2

def shoulder_rhythm(d,side,upper,lift=.32,reach=.22):
    """The collarbone follows a raised or reaching upper arm by about a third."""
    sg=SIDE[side]
    c=mv(tr(d.world['spine_03']),upper)
    elev=np.degrees(np.arcsin(np.clip(c[:,1],-1,1)))+90.   # 0 hanging, 90 level
    fore=np.degrees(np.arctan2(c[:,2],np.maximum(.15,np.abs(c[:,0]))))
    up=lift*np.maximum(0.,elev-38.)
    ahead=reach*np.clip(fore,-60,80)*ramp(elev,12.,60.)
    return ry(-sg*ahead)@rz(sg*np.minimum(up,30.))

def solve_arm(d,side,grip,frame,hold,*,rolls=None,bias=None,relax=1.,clav=None,smooth=1.6,trunk=(.185,.135),base=None,passes=2,pin=None,near=None):
    """Pose one arm so the fist holds `grip` with the weapon frame.

    grip (N,3): world position of the grip centre. frame (N,3,3): weapon axes.
    rolls: allowed fist rolls about the haft in degrees, or None when fixed.
    bias: optional (N,3) or (3,) elbow direction hint in chest space.
    base: optional fixed clavicle rotation relative to the chest.
    """
    kind=d.kind
    n=d.n
    sg=SIDE[side]
    u,v,w=('upperarm_'+side,'lowerarm_'+side,'hand_'+side)
    L=d.rig.local
    r1,r2=norm(L[v]),norm(L[w])
    along,thumb,palm_=anatomy(kind,side)
    fore0=unit(L[w])
    hinge0=unit(np.cross(L[v],L[w]))
    C=d.world['spine_03']
    rolls=np.array([0.]) if rolls is None else np.asarray(rolls,float)
    K=len(rolls)
    grip=np.broadcast_to(grip,(n,3))
    frame=np.broadcast_to(frame,(n,3,3))
    lean=np.zeros(n)
    flip=np.sign(np.cross(along,thumb)@palm_)
    def fists():
        T=r(palm_,flip*lean)
        h=np.stack([hold.hand(frame,q)@T for q in rolls],1)               # n,K,3,3
        return h,grip[:,None]-mv(h,hold.offset)                           # n,K,3
    hands,wrist=fists()
    phi=np.linspace(-np.pi,np.pi,J,endpoint=False)
    first=clav if clav is not None else (base if base is not None else I)
    d.bone('clavicle_'+side,world=C@first)
    trunk_lo=d.pos['pelvis'];trunk_hi=d.pos['neck_01']
    lo_,hi_=hold.tilt
    leans=bool(lo_ or hi_)
    if leans:passes=max(passes,3)
    for step in range(passes):
        S=d.origin(u)
        delta=wrist-S[:,None]
        dist=np.clip(norm(delta),np.sqrt(r1*r1+r2*r2-1.80*r1*r2),r1+r2-.004)
        a=unit(delta)
        mid=(dist**2+r1*r1-r2*r2)/(2*dist)
        h=np.sqrt(np.maximum(0.,r1*r1-mid*mid))
        # Parallel frame from a natural hanging arm to the current direction.
        ac=np.einsum('nji,nkj->nki',C,a)
        r0=unit(np.array([sg*.42,-.75,.50]))
        e0=unit(np.array([sg*.40,-.42,-.82])-r0*(np.array([sg*.40,-.42,-.82])@r0))
        ax=np.cross(np.broadcast_to(r0,ac.shape),ac)
        cs=ac@r0
        def carry(vv):
            vv=np.broadcast_to(vv,ac.shape)
            return vv*cs[...,None]+np.cross(ax,vv)+ax*(np.sum(ax*vv,-1)/np.maximum(1.+cs,.02))[...,None]
        e1=unit(carry(e0));e1=unit(e1-ac*np.sum(e1*ac,-1)[...,None])
        e2=np.cross(ac,e1)
        dirs=e1[:,:,None]*np.cos(phi)[None,None,:,None]+e2[:,:,None]*np.sin(phi)[None,None,:,None]
        up=(ac*mid[...,None])[:,:,None]+dirs*h[:,:,None,None]           # upper arm in chest space
        lo=(ac*dist[...,None])[:,:,None]-up
        U=unit(up);F=unit(lo)
        hinge=np.cross(U,F);hn=norm(hinge)
        hinge=hinge/np.maximum(hn,1e-6)[...,None]
        # Hand axes in chest space, per roll.
        Hc=np.einsum('nji,nkjl->nkil',C,hands)
        ha=(Hc@along)[:,:,None];ht=(Hc@thumb)[:,:,None];hp=(Hc@palm_)[:,:,None]
        dot=lambda p,q:np.sum(p*q,-1)
        fwd=dot(F,ha)
        bend=dot(F,hp)
        flex=np.degrees(np.arctan2(-bend,fwd))
        side_=np.degrees(np.arctan2(-dot(F,ht),np.hypot(fwd,bend)))
        if leans:
            free=side_-lean[:,None,None]
            want=np.clip(-(free+6.)*.8,-lo_,hi_)
            side_=free+want
        # Forearm twist: the part of the hand's rotation about the forearm, with
        # the bend of the wrist taken out. Stable even for a strongly bent wrist.
        base0=np.stack([fore0,hinge0,np.cross(fore0,hinge0)],1)
        hf,hh,hk=[(Hc@base0[:,c])[:,:,None] for c in range(3)]
        third=np.cross(F,hinge)
        tw=2.*np.arctan2(dot(third,hh)-dot(hinge,hk),1.+dot(F,hf)+dot(hinge,hh)+dot(third,hk)+1e-9)
        tw=np.degrees((tw+np.pi)%TAU-np.pi)*(1. if side=='l' else -1.)
        elev=np.degrees(np.arccos(np.clip(-U[...,1],-1,1)))
        out=np.degrees(np.arctan2(U[...,0]*sg,np.maximum(.2,-U[...,1])))
        back=np.degrees(np.arctan2(-U[...,2],np.maximum(.2,-U[...,1])))
        cost=1.15*soft(flex,*LIMIT['flex'],14.)+1.3*soft(side_,*LIMIT['side'],14.)+.8*soft(tw,*LIMIT['twist'],20.)
        cost=cost+relax*(.55*(np.maximum(0.,out-12.)/45.)**2+.9*(np.maximum(0.,-out-8.)/30.)**2
                         +.35*(elev/95.)**2+1.4*(np.maximum(0.,back-42.)/30.)**2)
        # Trunk: an elliptical column in chest space, from hips to collar.
        elbow=S[:,None,None]+np.einsum('nij,nkpj->nkpi',C,up)
        def pierce(point,width):
            col=(trunk_hi-trunk_lo)[:,None,None]
            rel=point-trunk_lo[:,None,None]
            t=np.clip(np.sum(rel*col,-1)/np.sum(col*col,-1),0.,1.)
            q=np.einsum('nji,nkpj->nkpi',C,rel-t[...,None]*col)
            rad=np.sqrt((q[...,0]/(trunk[0]+width))**2+(q[...,2]/(trunk[1]+width))**2)
            return np.maximum(0.,1.-rad)
        for f,rr in ((0.,.035),(.35,.03),(.7,.025)):
            cost=cost+90.*pierce(elbow*(1-f)+wrist[:,:,None]*f,rr)**2
        if bias is not None:
            hint=np.broadcast_to(np.asarray(bias,float),(n,3))[:,None,None]
            cost=cost+1.1*(1.-dot(dirs,unit(hint-ac[:,:,None]*dot(hint,ac[:,:,None])[...,None])))
        if K>1:cost=cost+.02*((rolls-np.median(rolls))/60.)[None,:,None]**2
        cost=cost+np.where(hn<1e-3,.5,0.)
        around=lambda a,c:(np.abs((a-c+180.)%360.-180.)/40.)**2
        if near is not None and K>1:cost=cost+near[1]*around(rolls,near[0])[None,:,None]
        for i,q in (pin or {}).items():
            # An action opens and closes with the arm of its stance.
            cost[i]=cost[i]+3.*around(np.degrees(phi),np.degrees(q['phi']))[None]+(3.*around(rolls,q['roll'])[:,None] if K>1 else 0.)
        path,roll=shortest(cost,phi,rolls,d.t,d.loop)
        ph=np.unwrap(phi[path]);kk=roll
        turnr=np.degrees(np.unwrap(np.radians(rolls[kk])))
        if smooth:
            ph=gaussian_filter1d(ph,smooth,mode='nearest') if not d.loop else loop_smooth(ph,smooth)
            rl=gaussian_filter1d(turnr,smooth,mode='nearest') if not d.loop else loop_smooth(turnr,smooth)
        else:rl=turnr
        if leans:
            lean=want[np.arange(n),kk,path]
            lean=gaussian_filter1d(lean,2.*smooth,mode='nearest') if not d.loop else loop_smooth(lean,2.*smooth)
        H=hold.hand(frame,rl)@r(palm_,flip*lean)
        W=grip-mv(H,hold.offset)
        # Rebuild the elbow direction with the smoothed angles.
        S=d.origin(u)
        ak=unit(W-S);akc=mv(tr(C),ak)
        axk=np.cross(np.broadcast_to(r0,akc.shape),akc);csk=akc@r0
        ek=e0*csk[:,None]+np.cross(axk,np.broadcast_to(e0,akc.shape))+axk*((axk@e0)/np.maximum(1.+csk,.02))[:,None]
        ek=unit(ek-akc*np.sum(ek*akc,-1)[:,None])
        pole=ek*np.cos(ph)[:,None]+np.cross(akc,ek)*np.sin(ph)[:,None]
        pole=mv(C,pole)
        if step<passes-1 and base is None and clav is None:
            dd=np.clip(norm(W-S),0,r1+r2-.004)
            m=(dd**2+r1*r1-r2*r2)/(2*np.maximum(dd,.05))
            upper=ak*m[:,None]+pole*np.sqrt(np.maximum(0.,r1*r1-m*m))[:,None]
            q=shoulder_rhythm(d,side,unit(upper))
            if n>5:q=qmat(unit(gaussian_filter1d(qtrack(q),2.2,axis=0,mode='wrap' if d.loop else 'nearest')))
            d.bone('clavicle_'+side,world=C@q)
    chain(d,u,v,w,W,pole)
    fold=d.world[v].copy()
    d.bone(w,world=H)
    roll_forearm(d,side)
    m=measure(d,side,H,fold)
    for k,x in m.items():d.proof[f'{k}_{side}']=np.abs(x)
    d.wrist=getattr(d,'wrist',{});d.wrist[side]=m
    d.proof['reach_'+side]=norm(d.pos[w]-W)
    # How the prop now sits in this hand.
    d.lean=getattr(d,'lean',{})
    d.lean[side]=tr(r(palm_,flip*lean))@hold.Q
    return dict(roll=rl,phi=ph,elbow=d.pos[v],miss=norm(d.pos[w]-W))

def measure(d,side,H,fold):
    """Signed wrist flexion, deviation and forearm twist of a posed arm."""
    along,thumb,palm_=anatomy(d.kind,side)
    L=d.rig.local
    fore0=unit(L['hand_'+side])
    F=mv(fold,np.broadcast_to(fore0,(d.n,3)))
    a,t,p=[mv(H,np.broadcast_to(x,(d.n,3))) for x in (along,thumb,palm_)]
    fw=np.sum(F*a,-1)
    out=dict(flex=np.degrees(np.arctan2(-np.sum(F*p,-1),fw)),side=np.degrees(np.arctan2(-np.sum(F*t,-1),np.hypot(fw,np.sum(F*p,-1)))))
    q=quat(tr(fold)@H)
    tw=2.*np.arctan2(q[:,:3]@fore0,q[:,3])
    out['twist']=np.degrees((tw+np.pi)%TAU-np.pi)*(1. if side=='l' else -1.)
    return out

def loop_smooth(x,s):
    """Gaussian over a closed loop, with a repeated last sample."""
    y=np.asarray(x[:-1],float)
    trend=x[-1]-x[0]
    turns=np.round(trend/TAU)*TAU if abs(trend)>3 else 0.
    base=np.linspace(0,turns,len(x))
    z=gaussian_filter1d(y-base[:-1],s,mode='wrap')
    return np.r_[z,z[0]]+base

def chain(d,u,v,w,target,pole):
    a,b=d.rig.local[v],d.rig.local[w]
    r_,s=norm(a),norm(b)
    start=d.origin(u)
    delta=target-start
    dist=np.clip(norm(delta),np.sqrt(r_*r_+s*s-1.80*r_*s),r_+s-.004)
    mid=(dist**2+r_*r_-s*s)/(2*dist)
    h=np.sqrt(np.maximum(0.,r_*r_-mid*mid))
    along=unit(delta)
    branch=unit(project(pole,along))
    upper=along*mid[:,None]+branch*h[:,None]
    lower=along*dist[:,None]-upper
    hinge=np.cross(upper,lower)
    small=norm(hinge)<1e-7
    hinge[small]=-np.cross(along,branch)[small]
    base=np.cross(a,b)
    d.bone(u,world=basis(upper,hinge)@basis(a,base).T)
    d.bone(v,world=basis(lower,hinge)@basis(b,base).T)
    d.bone(w)

def roll_forearm(d,side,share=.55):
    """Spread the fist's roll along the forearm, as the two bones there do."""
    fore,hand='lowerarm_'+side,'hand_'+side
    world=d.world[hand].copy()
    axis=unit(d.rig.local[hand])
    q=quat(d.loc[hand])
    tw=2.*np.arctan2(q[:,:3]@axis,q[:,3])
    tw=np.unwrap((tw+np.pi)%TAU-np.pi)
    tw-=TAU*np.rint((np.max(tw)+np.min(tw))/(2*TAU))
    d.bone(fore,world=d.world[fore]@r(axis,np.clip(np.degrees(tw)*share,-95.,95.)))
    d.bone(hand,world=world)

def shortest(cost,phi,rolls,t,loop,stiff=.012,rstiff=.010):
    """Viterbi over swivel and roll. cost: n,K,J."""
    n,K,J_=cost.shape
    dphi=np.degrees(np.abs((phi[:,None]-phi[None]+np.pi)%TAU-np.pi))
    dt=np.r_[1.,np.maximum(np.diff(t)*60.,.05)] if n>1 else np.array([1.])
    state=cost[0].copy()
    back=[]
    droll=np.abs(rolls[:,None]-rolls[None])
    if len(rolls)>1 and rolls.max()-rolls.min()>300:droll=np.minimum(droll,360.-droll)
    def sweep(state,seq):
        back=[]
        for i in seq:
            # Separable quadratic moves: first elbow, then roll.
            m=stiff*dphi**2/dt[i]
            a=state[:,:,None]+m[None]                    # K,J_from,J_to
            jb=a.argmin(1);best=np.take_along_axis(a,jb[:,None],1)[:,0]
            c=best[:,None]+rstiff*(droll**2)[:,:,None]/dt[i]    # Kfrom,Kto,J
            kb=c.argmin(0);state=np.take_along_axis(c,kb[None],0)[0]+cost[i]
            back.append((jb,kb))
        return state,back
    if loop and n>2:
        # Two laps settle the seam. Read the middle lap.
        state,_=sweep(state,range(1,n))
        state,back=sweep(state-state.min(),range(1,n))
    else:state,back=sweep(state,range(1,n))
    k,j=np.unravel_index(state.argmin(),state.shape)
    js=np.empty(n,int);ks=np.empty(n,int);js[-1],ks[-1]=j,k
    for i in range(n-1,0,-1):
        jb,kb=back[i-1]
        k0=kb[ks[i],js[i]];j0=jb[k0,js[i]]
        js[i-1],ks[i-1]=j0,k0
    if loop and n>2:js[-1],ks[-1]=js[0],ks[0]
    return js,ks

def free_arm(d,body,side,*,wrist=None,hang=None,smooth=1.):
    """An empty hand. Uses the captured wrist and elbow, palm along the forearm."""
    c=body.clav.get(side)
    d.bone('clavicle_'+side,local=c if c is not None else I)
    S=d.origin('upperarm_'+side)
    target=S+body.wrist[side] if wrist is None else wrist
    pole=body.elbow[side]
    chain(d,'upperarm_'+side,'lowerarm_'+side,'hand_'+side,target,pole)
    if side in body.fist:
        d.bone('hand_'+side,world=d.world['lowerarm_'+side]@body.fist[side])
