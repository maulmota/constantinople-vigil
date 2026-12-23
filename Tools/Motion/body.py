"""One body language for captured and authored motion.

A Body holds world-space signals on a time base: hips, torso rotations, feet,
knees, wrists and elbows. Rotations are changes from the fighter's upright
bind pose. Bodies can be cut, warped in time, blended and corrected, then
posed on the shipped skeleton. Metres, Y up, +Z forward, +X fighter's left.
"""
import copy
import sys
from pathlib import Path
STUDIO=Path(__file__).resolve().parent
for p in (str(STUDIO),str(STUDIO.parent/'Arsenal')):
    if p not in sys.path:sys.path.insert(0,p)
from rigio import *
from posing import Doll,mix,mix_rot,ramp,project,dots,angle,sample
from scipy.ndimage import gaussian_filter1d
from scipy.interpolate import CubicHermiteSpline
from scipy.spatial.transform import Slerp

SIDE={'l':1.,'r':-1.}
TORSO=('pelvis','spine_01','spine_02','spine_03','neck_01','head')
POINTS=('hip',)

def euler(m):
    """Yaw, pitch, bank in degrees. Pitch forward and yaw left are positive."""
    return Rotation.from_matrix(m).as_euler('YXZ',degrees=True)

def turn(yaw=0.,pitch=0.,bank=0.):
    y,p,b=np.broadcast_arrays(yaw,pitch,bank)
    m=Rotation.from_euler('YXZ',np.stack([y,p,b],-1).reshape(-1,3),degrees=True).as_matrix()
    return m.reshape(*y.shape,3,3)

def rotvec(m):return Rotation.from_matrix(m).as_rotvec()
def unrotvec(v):return Rotation.from_rotvec(v).as_matrix()

def resample(t,x,q):
    """Sample vectors or rotation matrices on a new time base."""
    x=np.asarray(x)
    q=np.clip(q,t[0],t[-1])
    if x.ndim==3:
        if len(t)==1:return np.broadcast_to(x[0],(len(q),3,3)).copy()
        return Slerp(t,Rotation.from_matrix(x))(q).as_matrix()
    if len(t)==1:return np.broadcast_to(x[0],(len(q),x.shape[1])).copy()
    i=np.clip(np.searchsorted(t,q,side='right')-1,0,len(t)-2)
    f=((q-t[i])/(t[i+1]-t[i]))[:,None]
    return x[i]*(1-f)+x[i+1]*f

class Body:
    def __init__(self,kind,t):
        self.kind=kind
        self.t=np.asarray(t,float)
        self.n=len(self.t)
        self.R={}
        self.hip=None
        self.clav={}
        self.foot={};self.footR={};self.toe={};self.knee={}
        self.wrist={}     # relative to the shoulder, in world axes
        self.elbow={}     # pole, in world axes
        self.fist={}      # hand rotation relative to the chest

    def fields(self):
        for d in (self.R,self.clav,self.foot,self.footR,self.toe,self.knee,self.wrist,self.elbow,self.fist):
            for k in d:yield d,k

    def at(self,q):
        """The same motion read at other times. q can run at any speed."""
        out=Body(self.kind,q)
        out.hip=resample(self.t,self.hip,q)
        for name in ('R','clav','foot','footR','toe','knee','wrist','elbow','fist'):
            setattr(out,name,{k:resample(self.t,v,q) for k,v in getattr(self,name).items()})
        return out

    def warp(self,t,anchors):
        """anchors: [(source seconds, clip seconds)]. Speeds blend smoothly."""
        a=np.array(sorted(anchors,key=lambda p:p[1]),float)
        s,d=a[:,0],a[:,1]
        if len(a)==1:q=s[0]+(t-d[0])
        else:
            m=np.diff(s)/np.diff(d)
            # Monotone tangents avoid a stop at every anchor.
            k=np.r_[m[0],2*m[1:]*m[:-1]/np.maximum(m[1:]+m[:-1],1e-6),m[-1]]
            q=CubicHermiteSpline(d,s,k)(np.clip(t,d[0],d[-1]))
            q=np.where(t<d[0],s[0]+(t-d[0])*m[0],q)
            q=np.where(t>d[-1],s[-1]+(t-d[-1])*m[-1],q)
        out=self.at(q)
        out.t=np.asarray(t,float)
        return out

    def copy(self):return copy.deepcopy(self)

    def blend(self,other,w):
        """w=0 keeps self, w=1 takes other. Both on the same time base."""
        w=np.broadcast_to(np.asarray(w,float),(self.n,))
        out=self.copy()
        out.hip=mix(self.hip,other.hip,w)
        for name in ('R','clav','footR','toe','fist'):
            a,b=getattr(self,name),getattr(other,name)
            for k in a:
                if k in b:getattr(out,name)[k]=mix_rot(a[k],b[k],w)
        for name in ('foot','knee','wrist','elbow'):
            a,b=getattr(self,name),getattr(other,name)
            for k in a:
                if k in b:getattr(out,name)[k]=mix(a[k],b[k],w)
        return out

    def rotate(self,deg):
        """Turn the whole performance about the vertical axis at the origin."""
        m=ry(np.broadcast_to(deg,(self.n,)).astype(float))
        self.hip=mv(m,self.hip)
        for name in ('R','clav','footR','toe','fist'):
            if name in ('clav','fist'):continue
            d=getattr(self,name)
            for k in d:d[k]=m@d[k]
        for name in ('foot','knee','wrist','elbow'):
            d=getattr(self,name)
            for k in d:d[k]=mv(m,d[k])
        return self

    def smooth(self,frames,parts=('R','clav'),loop=False):
        mode='wrap' if loop else 'nearest'
        for name in parts:
            d=getattr(self,name)
            for k in d:
                if d[k].ndim==3:d[k]=qmat(unit(gaussian_filter1d(qtrack(d[k]),frames,axis=0,mode=mode)))
                else:d[k]=gaussian_filter1d(d[k],frames,axis=0,mode=mode)
        return self

    def torso(self,**add):
        """Add yaw, pitch, bank in degrees, spread along the spine.

        body.torso(yaw=.., pitch=.., bank=..) leaves the pelvis alone.
        """
        m=turn(add.get('yaw',0.),add.get('pitch',0.),add.get('bank',0.))
        v=rotvec(np.broadcast_to(m,(self.n,3,3)))
        for k,f in (('spine_01',.30),('spine_02',.66),('spine_03',1.),('neck_01',add.get('neck',.62)),('head',add.get('head',.25))):
            self.R[k]=unrotvec(v*f)@self.R[k]
        return self

    # ---- Pose on the skeleton -------------------------------------------
    def doll(self,loop=False):
        d=Doll(self.kind,self.t,loop=loop)
        self.lower(d)
        for s in 'lr':
            c=self.clav.get(s)
            d.bone('clavicle_'+s,local=c if c is not None else I)
        d.fk()
        return d

    def lower(self,d):
        b=d.b
        hip=np.array(self.hip)
        d.trans['pelvis']=hip-d.pos['Root']
        d.bone('pelvis',world=self.R['pelvis'])
        # Never overstretch a leg. Give up height, not foot contact.
        for s in 'lr':
            off=mv(self.R['pelvis'],b['thigh_'+s]-b['pelvis'])
            _,cap=d.limits('thigh_'+s,'calf_'+s,'foot_'+s,False)
            cap-=.003
            foot=self.foot[s]
            flat=np.sum((hip[:,[0,2]]+off[:,[0,2]]-foot[:,[0,2]])**2,1)
            hip[:,1]=np.minimum(hip[:,1],foot[:,1]-off[:,1]+np.sqrt(np.maximum(.05,cap**2-flat)))
        d.trans['pelvis']=hip-d.pos['Root']
        d.bone('pelvis',world=self.R['pelvis'])
        for k in TORSO[1:]:d.bone(k,world=self.R[k])
        for s in 'lr':
            u,v,w='thigh_'+s,'calf_'+s,'foot_'+s
            d.chain(u,v,w,self.foot[s],self.knee[s],arm=False)
            d.bone(w,world=self.footR[s])
            d.bone('ball_'+s,world=self.toe[s])
        d.fk()
        return d

def steady_knee(hip,knee,ankle,ahead):
    """Knee direction, falling back on the toes when the leg is nearly straight."""
    along=unit(ankle-hip)
    bend=project(knee-hip,along)
    size=norm(bend)
    front=unit(project(ahead,along))
    w=ramp(size,.012,.06)
    return unit(front*(1-w)[:,None]+unit(bend)*w[:,None])

def standing(kind):
    """Bind-pose arm and leg measures of one fighter."""
    b=rig(kind).bind
    leg=norm(b['calf_l']-b['thigh_l'])+norm(b['foot_l']-b['calf_l'])
    arm=norm(b['lowerarm_l']-b['upperarm_l'])+norm(b['hand_l']-b['lowerarm_l'])
    return b,leg,arm

def adopt(take,kind,*,ground=None):
    """Retarget a Take to a fighter. Foot height and proportions are matched."""
    b,leg,arm=standing(kind)
    p,r_=take.pos,take.rot
    out=Body(kind,take.t)
    sleg=np.median(norm(p['calf_l']-p['thigh_l'])+norm(p['foot_l']-p['calf_l']))
    sarm=np.median(norm(p['lowerarm_l']-p['upperarm_l'])+norm(p['hand_l']-p['lowerarm_l']))
    k=leg/sleg
    a0=ground if ground is not None else min(np.percentile(p['foot_l'][:,1],3),np.percentile(p['foot_r'][:,1],3))
    lift=lambda v:np.stack([v[:,0]*k,b['foot_l'][1]+(v[:,1]-a0)*k,v[:,2]*k],-1)
    for n in TORSO:out.R[n]=r_[n].copy()
    mid=.5*(p['thigh_l']+p['thigh_r'])
    center=.5*(b['thigh_l']+b['thigh_r'])
    out.hip=lift(mid)+mv(out.R['pelvis'],b['pelvis']-center)
    for s in 'lr':
        out.foot[s]=lift(p['foot_'+s])
        out.foot[s][:,1]=np.maximum(out.foot[s][:,1],b['foot_l'][1])
        out.footR[s]=r_['foot_'+s].copy()
        out.toe[s]=r_['ball_'+s].copy()
        out.knee[s]=steady_knee(p['thigh_'+s],p['calf_'+s],p['foot_'+s],r_['foot_'+s][:,:,2]+.3*r_['pelvis'][:,:,2])
        shoulder,elbow,wrist=p['upperarm_'+s],p['lowerarm_'+s],p['hand_'+s]
        out.wrist[s]=(wrist-shoulder)*arm/sarm
        out.elbow[s]=unit(project(elbow-shoulder,unit(wrist-shoulder)))
        out.clav[s]=tr(r_['spine_03'])@r_['clavicle_'+s]
        out.fist[s]=tr(r_['lowerarm_'+s])@r_['hand_'+s] if 'lowerarm_'+s in r_ else np.broadcast_to(I,(take.n,3,3)).copy()
    out.scale=k
    return out
