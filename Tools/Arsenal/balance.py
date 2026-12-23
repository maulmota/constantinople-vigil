"""Temporal inverse kinematics for coupled hands and grips, baked offline.

A broad swing can put a mathematically reachable fist backwards on its wrist.
Solve the *forearm* and the direction of the middle knuckle at the same time.
Each frame sees its neighbours, so a fast strike does not flip an elbow pole.
The subsequent two-bone reconstruction enforces exact lengths and grip locks.
"""
import numpy as np
from scipy.linalg import solveh_banded
from rigio import *
from weapons import grip,palm,SUPPORT

def dot(a,b): return np.sum(a*b,axis=-1)
def project(a,d): return a-dot(a,d)[...,None]*d

def successive(t,scale,weight):
    """Velocity and changes in velocity at irregularly spaced action keys."""
    n=len(t)
    fs=np.maximum(np.diff(t)*60,.002)
    v=np.zeros((n-1,n))
    idx=np.arange(n-1)
    v[idx,idx]=-1/fs
    v[idx,idx+1]=1/fs
    a=(v[1:]-v[:-1])*(2/(fs[1:]+fs[:-1]))[:,None]
    vv=v*np.sqrt(fs)[:,None]
    aa=a*np.sqrt(.5*(fs[1:]+fs[:-1]))[:,None]
    vel=vv.T@vv
    acc=aa.T@aa
    return vel,acc

def minimize(t,x,residual,velocity,jerk,steps):
    n,k=x.shape
    D=np.eye(k)[None,:,:]*1.e-5
    fast,slow=successive(t,velocity,jerk)
    mv=1./np.asarray(velocity)**2
    ma=1./np.asarray(jerk)**2
    def smooth(q):
        return (fast@q)*mv+(slow@q)*ma
    def cost(q):
        r=residual(q[:,None,:])
        return np.sum(r*r)+np.sum(q*smooth(q))
    first=cost(x)
    damp=np.tile([1.,1.,1.],k//3)
    damp[np.asarray(velocity)<.2]=45.
    damp=damp*np.asarray(velocity).mean()
    idx=np.arange(0,n*k,k)[:,None]
    normal=np.zeros((2*k+1,n*k))
    for i in range(3):
        normal[i*k,:(n-i)*k]=(np.diagonal(fast,offset=i)[:,None]*mv+np.diagonal(slow,offset=i)[:,None]*ma).ravel()
    penalty=1.
    for iteration in range(steps):
        r=residual(x[:,None,:])
        J=(residual(x[:,None,:]+D)-r)*1.e5
        grad=J@tr(r)
        h=J@tr(J)
        system=normal.copy()
        for diagonal in range(k):
            system[diagonal,(idx+np.arange(k-diagonal)[None,:]).ravel()]+=np.diagonal(h,offset=diagonal,axis1=1,axis2=2).ravel()
        grad=grad[:,:,0]+smooth(x)
        ok=False
        for _ in range(5):
            s=system.copy()
            s[0]+=np.tile(damp*penalty,n)
            delta=solveh_banded(s,-grad.ravel(),lower=True,overwrite_ab=True,check_finite=False).reshape(n,k)
            for step in [1.,.5,.25,.1]:
                candidate=x+delta*step
                error=cost(candidate)
                if error<first:
                    reduction=(first-error)/max(first,1.)
                    x=candidate
                    first=error
                    ok=True
                    break
            if ok:
                penalty=max(.2,penalty*.47)
                break
            penalty*=9.
        if not ok or reduction<.0001:
            break
    return x

def solve(d, rp, RM, lp, LM, span, steps=11):
    k=d.kind
    two=span is not None
    b=d.b
    r1,r2=norm(d.rig.local["lowerarm_r"]),norm(d.rig.local["hand_r"])
    l1,l2=norm(d.rig.local["lowerarm_l"]),norm(d.rig.local["hand_l"])
    r0=d.origin("upperarm_r")
    l0=d.origin("upperarm_l")
    refer=d.world["spine_03"]
    centerline=np.stack([d.pos["pelvis"],d.pos["spine_02"],d.pos["spine_03"],
                         d.pos["neck_01"]*.56+d.pos["spine_03"]*.44,d.pos["head"]],axis=1)
    radii=np.array([.199,.207,.202,.174,.137])
    right_rear=dict(varangian=.156,spatharios=.11,melodos=.14,alchemist=.28)[k]/SCALE[k]
    right_end=dict(varangian=1.247,spatharios=.914,melodos=.76,alchemist=1.217)[k]/SCALE[k]
    lock=dict(varangian=1.92,spatharios=1.45,melodos=.55,alchemist=.56)[k]
    axis_weight=dict(varangian=6.8,spatharios=6.75,melodos=6.1,alchemist=9.1)[k]
    other_weight=4.1 if k=="spatharios" else .53
    if two:
        span=np.broadcast_to(np.asarray(span),(len(rp),))
    def coeff(side):
        f=palm(k,side).T
        return f@grip(k,side), f@unit(d.rig.local["middle_01_"+side])
    right,knuckler=coeff("r")
    left,knucklel=coeff("l")
    outward_r=mv(refer,np.array([-.084,-.177,-.075]))
    outward_l=mv(refer,np.array([.084,-.177,-.075]))
    # A tilted body is approximated by a capsule from the hips to the
    # clavicles. Preserve the physical volume of a fitted torso under the
    # forearms instead of checking only the shaft and the fists.
    lower=d.socket('pelvis',np.array([0.,.057,.011]))
    upper=d.socket('spine_03',np.array([0.,.181,.038]))
    axis=upper-lower
    along=axis/np.maximum(dot(axis,axis)[:,None],1.e-6)
    girth=dict(varangian=.214,spatharios=.234,melodos=.190,alchemist=.211)[k]
    def forearm_collision(e,w,sg):
        points=np.stack([e,.56*e+.44*w,.13*e+.87*w],-2)
        u=points-lower[:,None,None,:]
        t=np.clip(dot(u,along[:,None,None,:]),0.,1.)[...,None]
        offset=u-t*axis[:,None,None,:]
        side=sg*dot(offset,refer[:,None,None,:,0])
        depth=dot(offset,refer[:,None,None,:,2])
        # A front guard may cross the chest while remaining clear of it.
        # At the sides prevent an elbow slipping inside or behind the ribs.
        thickness=girth+np.array([.050,.042,.028])-.036*(depth/.25)**2
        clearance=np.minimum(.0,norm(offset)-np.maximum(.126,thickness))
        outside=np.minimum(.0,side[...,0]+np.maximum(.0,depth[...,0]-.074)*1.08-.197)
        return np.concatenate([clearance*68.,outside[...,None]*36.],-1)
    # Front and axis are independent state variables with a unit constraint.
    # The in-plane roll is free to compensate for changing the elbow angle.
    def reach(u,v,m):
        return np.cross(u,v)*m[0]+u*m[1]+v*m[2]
    def unpack(x):
        p,y,z,e1,e2,z2=[x[...,i:i+3] for i in range(0,18,3)]
        if two:
            p2=p+span[:,None,None]*y
            y2=y
        else:
            p2,y2=x[...,18:21],x[...,21:24]
        return p,y,z,e1,e2,z2,p2,y2
    def error(x):
        p,y,z,e1,e2,z2,p2,y2=unpack(x)
        w1=p-reach(y,z,right)
        w2=p2-reach(y2,z2,left)
        u1=(e1-r0[:,None,:])/r1
        u2=(e2-l0[:,None,:])/l1
        arm1=(w1-e1)/r2
        arm2=(w2-e2)/l2
        fist1=reach(y,z,knuckler)
        fist2=reach(y2,z2,knucklel)
        n1=dot(arm1,fist1)
        n2=dot(arm2,fist2)
        residuals=[
            (p-rp[:,None,:])*21.,
            (y-RM[:,None,:,1])*axis_weight,
            (z-RM[:,None,:,2])*lock,
            (z2-LM[:,None,:,2])*other_weight,
            (p2-lp[:,None,:])*(13. if two else 19.),
            (e1-.5*(r0[:,None,:]+w1)-outward_r[:,None,:])*8.5,
            (e2-.5*(l0[:,None,:]+w2)-outward_l[:,None,:])*8.5,
            forearm_collision(e1,w1,-1.),
            forearm_collision(e2,w2,1.),
            (arm1-fist1)*1.78,
            (arm2-fist2)*1.78]
        if not two:
            residuals.append((y2-LM[:,None,:,1])*(5.5 if k=="spatharios" else 3.8))
        scalars=[
            (dot(u1,u1)-1.)*56.,(dot(u2,u2)-1.)*56.,
            (dot(arm1,arm1)-1.)*56.,(dot(arm2,arm2)-1.)*56.,
            (dot(y,y)-1.)*30.,(dot(y2,y2)-1.)*30.,
            (dot(z,z)-1.)*30.,(dot(z2,z2)-1.)*30.,
            dot(y,z)*37.,dot(y2,z2)*37.,
            np.minimum(0.,n1-.49)*19.,np.minimum(0.,n2-.49)*19.,
            np.maximum(.0,dot(u1,arm1)-.898)*15.,np.maximum(.0,dot(u2,arm2)-.898)*15.,
            np.minimum(.0,dot(u1,arm1)+.812)*19.,np.minimum(.0,dot(u2,arm2)+.812)*19.,
            np.minimum(.0,norm(w1-w2)-.141)*66.,
            np.minimum(.0,norm(e1-e2)-.167)*44.,
        ]
        for f in (.15,.49,.84):
            c1=(1.-f)*e1+f*w1
            c2=(1.-f)*e2+f*w2
            scalars.append(np.minimum(.0,norm(c1-c2)-.129)*54.)
        # Verify the butt as well as the forward shaft. Avoid overcorrecting
        # for the tilted abdomen while a crouch is in progress.
        delta=centerline[:,None,:,:]-p[:,:,None,:]
        t=np.clip(dot(delta,y[:,:,None,:]),-right_rear,right_end)
        distance=norm(delta-t[...,None]*y[:,:,None,:])
        residuals.append(np.minimum(.0,distance-radii)*(145. if k=='varangian' else 61.))
        cp=centerline[:,None,:,:]
        residuals.append(np.minimum(.0,norm(p2[:,:,None,:]-cp)-radii-.031)*48.)
        residuals.append(np.minimum(.0,norm(p[:,:,None,:]-cp)-radii-.031)*48.)
        if not two:
            # Buckler/bell should not bisect the gripping wrist or cutting arc.
            m=p2+.088*z2 if k=="spatharios" else p2-.142*y2
            closest=np.clip(dot(m-p,y),-right_rear,right_end)
            clearance=.209 if k=="spatharios" else .098
            scalars.append(np.minimum(0.,norm(m-p-y*closest[...,None])-clearance)*61.)
        residuals.append(np.stack(scalars,-1))
        return np.concatenate(residuals,axis=-1)
    init=[rp,RM[:,:,1],RM[:,:,2],d.pos["lowerarm_r"],d.pos["lowerarm_l"],LM[:,:,2]]
    velocities=[.116,.45,.42,.086,.086,.36]
    changes=[.029,.152,.126,.018,.018,.091]
    if not two:
        init.extend([lp,LM[:,:,1]])
        velocities.extend([.107,.415])
        changes.extend([.028,.127])
    x=minimize(d.t,np.concatenate(init,-1),error,np.repeat(velocities,3),np.repeat(changes,3),steps)
    if d.loop:
        t=d.t
        blend=.5*np.clip(1.-np.minimum(t,t[-1]-t)/.098,0.,1.)**2
        correction=(x[-1]-x[0])
        x+=blend[:,None]*np.where(t<t[-1]/2,1.,-1.)[:,None]*correction[None,:]
    p,y,z,e1,e2,z2,p2,y2=[v[:,0,:] for v in unpack(x[:,None,:])]
    M=basis(y,z)
    N=basis(y2,z2)
    if two:
        p2=p+span[:,None]*M[:,:,1]
    return p,M,p2,N,e1,e2
