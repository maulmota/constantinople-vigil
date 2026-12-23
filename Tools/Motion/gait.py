"""Turn a straight capture into one clean stride at the game's speed.

The result is a Body in the fighter's moving frame. A planted foot travels
backwards at exactly the clip speed, which the runtime plant relies on.
"""
from body import *
import takes

def planted(foot,rate=60.,low=.055,speed=.75):
    """Foot support mask from the ankle and toe in the world."""
    v=norm(np.gradient(foot,axis=0))*rate
    return v<speed

def touchdowns(take,side):
    toe,ankle=take.pos['ball_'+side],take.pos['foot_'+side]
    v=np.minimum(norm(np.gradient(toe,axis=0)),norm(np.gradient(ankle,axis=0)))*take.rate
    down=v<1.25
    down=np.convolve(down,np.ones(3),'same')>=2
    edge=np.where(down[1:]&~down[:-1])[0]+1
    keep=[]
    for e in edge:
        if not keep or e-keep[-1]>.28*take.rate:keep.append(e)
    return np.array(keep),down

def stride(take,kind,direction,*,speed,seconds,frames=None,reach=1.,pick=None,width=1.,turn_to=None,face=None):
    """One left-to-left stride. direction: unit (x,z) of travel in the clip.

    speed, seconds: the wanted clip speed and length. The captured stride is
    scaled along its travel so that speed*seconds equals its length.
    """
    b,leg,arm=standing(kind)
    vel=(take.root[-1]-take.root[0])/take.t[-1]
    L,down=touchdowns(take,'l')
    Rr,downr=touchdowns(take,'r')
    assert len(L)>=1,(take.name,L)
    body=adopt(take,kind)
    k=body.scale
    # Subtract the performer's root path.
    path=take.root*k
    for d in (body.foot,):
        for s in d:d[s]=d[s]-path*[1,0,1]
    body.hip=body.hip-path*[1,0,1]
    period=np.diff(L)
    best=None
    n=body.n
    spans=[(L[i],L[i+1]) for i in range(len(L)-1)]
    if not spans:
        # The whole capture is a single loop.
        spans=[(0,n-1)]
    for a,c in spans:
        if a<3 or c+3>=n:
            bad=.6
        else:bad=0.
        err=sum(norm(rotvec(tr(body.R[j][a])@body.R[j][c])[None])[0] for j in TORSO)+3*norm((body.hip[a]-body.hip[c])[None])[0]
        err+=4*sum(norm((body.foot[s][a]-body.foot[s][c])[None])[0] for s in 'lr')+bad
        if best is None or err<best[0]:best=(err,a,c)
    err,a,c=best
    if pick is not None:a,c=spans[pick]
    src=(c-a)/take.rate
    m=int(round(seconds*60))
    q=body.t[a]+np.linspace(0,1,m+1)*(body.t[c]-body.t[a])
    out=body.at(q)
    out.t=np.arange(m+1)/60.
    # Spread the seam mismatch over the loop.
    w=np.linspace(0,1,m+1)
    ease=w-.5
    def close(x):
        if x.ndim==3:
            e=rotvec(x[0]@x[-1].T)
            return unrotvec(e[None]*ease[:,None])@x
        return x+(x[0]-x[-1])*ease[:,None]
    out.hip=close(out.hip)
    for name in ('R','clav','foot','footR','toe','knee','wrist','elbow','fist'):
        d=getattr(out,name)
        for j in d:
            d[j]=close(d[j])
            if name in ('knee','elbow'):d[j]=unit(d[j])
    # Scale stride length along travel, then re-plant the support foot.
    dirn=np.array([direction[0],0.,direction[1]],float);dirn/=norm(dirn[None])[0]
    got=(vel@dirn)*k*src
    want=speed*seconds
    s=want/got
    lat=np.array([dirn[2],0,-dirn[0]])
    for f in 'lr':
        o=out.foot[f]
        mid=out.hip.mean(0)
        along=(o-mid)@dirn
        side=(o-mid)@lat
        out.foot[f]=mid*[1,0,1]+dirn*(along*s)[:,None]+lat*(side*width)[:,None]+Y*o[:,1:2]
    out.marks=dict(duration=round(m/60.,6),loop=True,speed=round(speed,4),travel=[round(want*dirn[0],4),round(want*dirn[2],4)])
    marks={}
    for f,edge in (('l',L),('r',Rr)):
        u=((edge-a)/(c-a))%1.
        marks[f]=float(np.median(u) if f=='r' else 0.)
        u=u[(edge>=a)&(edge<c+1)]
        if len(u):marks[f]=float(u[0]%1.)
    out.marks['footL']=[round(marks['l']*m/60.,6)]
    out.marks['footR']=[round(marks['r']*m/60.,6)]
    plant(out,{'l':down,'r':downr},a,c,dirn*speed,b)
    return out

def plant(out,down,a,c,vel,b):
    """Lock each support interval to a point moving back at the clip speed."""
    n=out.n-1
    phase=np.linspace(0,1,n+1)[:-1]
    for f in 'lr':
        idx=(a+phase*(c-a))
        mask=down[f][np.clip(np.round(idx).astype(int),0,len(down[f])-1)]
        mask=np.convolve(np.r_[mask[-1:],mask,mask[:1]].astype(float),np.ones(3),'valid')>=2
        foot=out.foot[f][:-1].copy()
        toe=out.toe[f][:-1]
        # Anchor the ball of the foot, since the heel peels before the toes.
        ball0=b['ball_'+f]-b['foot_'+f]
        R=out.footR[f][:-1]
        ball=foot+mv(R,ball0)
        runs=[]
        if mask.any() and not mask.all():
            start=np.where(mask&~np.roll(mask,1))[0]
            for s in start:
                e=s
                while mask[(e+1)%n]:e+=1
                runs.append((s,e))
        fix=np.zeros((n,3));w=np.zeros(n)
        for s,e in runs:
            ii=np.arange(s,e+1)
            j=ii%n
            t=(ii-ii[0])/60.
            rel=ball[j]+vel[None]*t[:,None]
            anchor=np.median(rel,0)
            anchor[1]=b['ball_'+f][1]
            goal=anchor-vel[None]*t[:,None]
            fix[j]=goal-ball[j]
            w[j]=1.
        # Ease the correction into the swing on both sides.
        off=np.zeros_like(fix)
        good=np.where(w>0)[0]
        if len(good):
            ext=np.r_[good-n,good,good+n]
            vals=np.r_[fix[good],fix[good],fix[good]]
            for x in range(3):off[:,x]=np.interp(np.arange(n),ext,vals[:,x])
            off=gaussian_filter1d(off,1.1,axis=0,mode='wrap')
            off=np.where(w[:,None]>0,fix*.75+off*.25,off)
        foot=foot+off
        foot[:,1]=np.maximum(foot[:,1],b['foot_'+f][1]-.004)
        out.foot[f]=np.r_[foot,foot[:1]]

def carry_wrist(body,side,gain):
    """The captured arm swing around its mean, in chest space, scaled."""
    C=body.R['spine_03']
    w=mv(tr(C),body.wrist[side])
    return (w-w[:-1].mean(0))*np.asarray(gain,float)
