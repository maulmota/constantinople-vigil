"""Mechanical dimensions and small workshop tools for the Horologist.
Metres. Y up. Z toward the aisle. All joints have identity bind rotations.
"""
from pathlib import Path
from math import pi, tau, radians, degrees, sin, cos, sqrt, atan2, acos
from functools import lru_cache
import numpy as np
import sys
from scipy.spatial.transform import Rotation
from scipy.interpolate import PchipInterpolator

HERE=Path(__file__).resolve().parent
PROJECT=next(f for f in HERE.parents if (f/'Tools/Monsters/studio.py').is_file())
DEPLOYED=HERE==PROJECT/'Tools/Hour/Model'
BANK=(HERE.parent if DEPLOYED else HERE)/'Models'
REVIEW=PROJECT/'Saved/Next/Hour/Model' if DEPLOYED else HERE
sys.path.insert(0,str(PROJECT/'Tools/Monsters'))
import studio
from studio import vec, grid, linear, mix, curve, smooth, easy, rot, unit, saturate, noise
sys.path.pop(0)

X,Y,Z=np.eye(3)
I=np.eye(3)
O=np.zeros(3)
R,L=('R',-1),('L',1)
SIDES=(R,L)
def V(*v):return np.array(v,dtype=float)
def rx(a):return rot(x=a)
def ry(a):return rot(y=a)
def rz(a):return rot(z=a)
def length(v):return np.linalg.norm(v,axis=-1)
def frame(y,z):
    y=unit(np.asarray(y))
    x=unit(np.cross(y,z))
    if length(x)<.99:raise ValueError(('singular basis',y,z))
    return np.stack((x,y,np.cross(x,y)),axis=1)
def orient(axis):
    return frame(axis,Z if abs(unit(axis)@Z)<.92 else X)
def radius(a):return vec(np.sin(a),0,np.cos(a))
def spoke(a):return vec(np.sin(a),np.cos(a),0)
def around(v,a):return Rotation.from_rotvec(unit(v)*radians(a)).as_matrix()
def fillet(p,n=12):return curve(p,n)

BASE=V(0,1.04,0)
RATCHET=V(0,1.42,0)
TOOTH=V(0,1.42,.98)
CAGE=V(0,1.47,0)
AXIS=V(0,3.15,0)
MASK=V(0,2.52,.49)
SHAFT=V(.332,2.247,.418)
THROAT=V(0,2.359,.418)
CHEST=V(0,1.81,.618)
DIAL=V(0,1.822,.696)
RECEIVER=V(-.251,1.907,.752)
ORBIT=.76
RINGS=(1.16,.95,.76)
MERIDIAN=17.
CROWN=1.27/cos(radians(MERIDIAN))
HEEL=V(0,1.04,1.)
LINK=2.5/3
PINS=[HEEL+Z*i*LINK for i in range(4)]
ALTAR=V(0,1.51,.846)
STOW=160.
HEIGHT=4.42
STAND=.172
HIP=.918
THIGH=.525
CALF=.501
KNEE=.142
UPPER=.615
FORE=.624
STEP_TICKS=60
SPEED=2.35
HAND_R=.053
ACTIONS={'hour_sweep':(72,28,78),'hour_sweep_pair':(72,28,6),
         'hour_return':(60,28,90),'hour_sight':(78,6,72),
         'hour_noon':(168,1,81),'hour_noon_reverse':(168,1,81),'hour_eclipse':(48,24,48)}
STATES={'idle':(360,True),'walk':(6*STEP_TICKS,True),'walk_f':(6*STEP_TICKS,True),
        'spawn':(90,False),'hit_light':(18,False),'hit_heavy':(33,False),
        'staggered':(180,False),'stagger':(180,False),'death':(114,False),'executed':(78,False)}

def shoulder(s):return V(s*.593,1.945,.049)
def axle(s):return V(s*.577,1.904 if s<0 else 1.833,.569)
def crank(s):return V(-.132,.075,.395) if s<0 else V(.072,.146,.395)
def handle(s,angle=0.):return axle(s)+rz(angle)@crank(s)
def wrist(s):return V(s*.148,.072,-.078)
def hip(s):return V(s*.475,HIP,-.045)
def ankle(s):return V(s*.56,STAND,.01)

def joint(a,c,l1,l2,pole):
    d=length(c-a)
    if d>=l1+l2 or d<=abs(l1-l2):raise ValueError(('unreachable',a,c,d,l1,l2))
    f=(c-a)/d
    e=unit(pole-(pole@f)*f)
    m=(l1*l1-l2*l2+d*d)/(2*d)
    return a+m*f+sqrt(l1*l1-m*m)*e

def arm(s,angle=0.,twist=0.,roll=0.,shrug=0.,slide=0.):
    a=shoulder(s)+shrug*Y
    c=handle(s,angle)+rz(twist)@wrist(s)+slide*Y
    pole=around(c-a,s*roll)@V(s,-.388,-.065)
    return a,joint(a,c,UPPER,FORE,pole),c

def leg(s,shift=O,step=O):
    a=hip(s)+shift
    c=ankle(s)+step
    return a,joint(a,c,THIGH,CALF,V(s*.074,0.,1.)),c

def slide(displacement=O):
    end=THROAT+displacement
    return SHAFT,joint(SHAFT,end,.20,.20,-X-Y),end
def rig(r):
    r.bone('underframe','root',BASE)
    r.bone('pivot','underframe',BASE)
    r.bone('sled','pivot',PINS[0])
    r.bone('carriage','sled',PINS[0])
    r.bone('heel','carriage',PINS[0])
    r.bone('finA','heel',PINS[0]+.738*Z)
    r.bone('finB','heel',PINS[0]+.738*Z)
    r.bone('gate','heel',PINS[1])
    r.bone('lancet','gate',PINS[2])
    r.bone('lens','lancet',PINS[3]-.105*Z)
    for name,bone,offset in [('pivot','pivot',O),('heel','heel',O),('needle','lancet',Z*LINK),
             ('lens','lens',.105*Z),('hingeA','gate',O),('hingeB','lancet',O),
             ('weaponBase','heel',O),('weaponTip','lancet',Z*LINK)]:
        r.socket(name,bone,offset)
    r.bone('ratchet','underframe',RATCHET)
    r.socket('ratchet','ratchet')
    r.bone('escapement','underframe',ALTAR)
    r.socket('tooth','underframe',TOOTH-BASE)
    r.bone('thorax','underframe',CAGE)
    r.socket('chest','thorax',CHEST-CAGE)
    for k,s in SIDES:
        a,b,c=leg(s)
        r.bone('thigh'+k,'underframe',a)
        r.bone('calf'+k,'thigh'+k,b)
        r.bone('foot'+k,'calf'+k,c)
        r.socket('foot'+k,'foot'+k,-Y*STAND)
        r.bone('kneeCap'+k,'calf'+k,b)
        r.socket('knee'+k,'kneeCap'+k,-Y*KNEE)
        r.bone('skirt'+k,'underframe',V(s*.707,.916,0.))
        r.bone('crank'+k,'thorax',axle(s))
        r.bone('hand'+k,'crank'+k,handle(s))
        r.bone('upper'+k,'thorax',shoulder(s))
        r.bone('fore'+k,'upper'+k,arm(s)[1])
        r.socket('hand'+k,'hand'+k)
        r.socket('grip'+k,'crank'+k,crank(s))
        r.socket('keyGrip' if s<0 else 'pawlGrip','crank'+k,crank(s))
        r.socket('wrist'+k,'hand'+k,wrist(s))
        r.socket('cuff'+k,'fore'+k,arm(s)[2]-arm(s)[1])
        r.bone('pendant'+k,'upper'+k,shoulder(s)+V(s*.074,-.087,-.123))
    # The crest carries both concentric pivots and the mask's cheek trunnions.
    r.bone('armillary','underframe',AXIS)
    r.socket('axis','armillary')
    r.bone('neckA','armillary',SHAFT)
    r.bone('neckB','neckA',slide()[1])
    r.bone('throat','armillary',THROAT)
    r.bone('mask','throat',MASK)
    r.socket('head','mask',[0,.036,.106])
    for k in range(3):
        r.bone('circle'+str(k),'armillary',AXIS)
        r.socket('zenith'+str(k),'circle'+str(k),RINGS[k]*Y)
        r.socket('east'+str(k),'circle'+str(k),RINGS[k]*X)
    for name in ['sun','moon']:
        r.bone(name+'Spindle','armillary',AXIS)
        r.bone(name,name+'Spindle',AXIS+Y*ORBIT)
        r.socket(name,name)
    r.bone('occultor','moon',AXIS+Y*ORBIT)
    r.bone('drop','armillary',V(0,2.919,.327))
    r.socket('drop','drop')
    r.socket('receiver','thorax',RECEIVER-CAGE)
    for n in range(3):
        p=DIAL+V(.145*(n-1),-.046*abs(n-1),0)
        r.bone('star'+str(n),'thorax',p)
        r.socket('star'+str(n),'star'+str(n))
    for n in range(4):
        a=(n-1.5)*.349
        p=V(.737*sin(a),1.634,.737*cos(a))
        r.bone('aperture'+str(n),'thorax',p)
        r.socket('aperture'+str(n),'aperture'+str(n),Z*.129)

class Keeper(studio.Sculpture):
    def __init__(self):
        super().__init__('horologist',HEIGHT)
        rig(self)
    def count(self):
        return sum(len(a[-1]) for g in self.parts.values() for a in g)
    def turn(self,m,b,p,axis,profile,n=16,tint=1.,uv=(1,1)):
        self.lathe(m,profile,b,n,tint,p,orient(axis),uv)
    def rod(self,m,b,a,c,r,tint=1.,n=12):
        d=length(c-a)
        ri,rj=(r,r) if np.isscalar(r) else r
        e=min(.18*min(ri,rj),.28*d)
        self.turn(m,b,a,c-a,[(0,.0),(0,ri*.91),(e,ri),(d-e,rj),(d,rj*.91),(d,.0)],n,tint,(.61,2.5))
    def rivet(self,b,p,norm,r=.014,m='gold',tint=1.,n=8):
        self.turn(m,b,p,norm,[(-r*.21,r*.73),(.08*r,r),(.44*r,r*.74),(.56*r,.37*r),(.57*r,0.)],n,tint)
    def washer(self,m,b,p,norm,r,h,tint=1.,n=14):
        d=h*.5
        self.turn(m,b,p,norm,[(-d,r*.84),(-.63*d,r),(.57*d,r),(d,r*.88)],n,tint)
    def tube(self,m,b,line,r,tint=1.,n=6,**kw):
        self.sweep(m,line,r,b,tint,n,**kw)
    def bead(self,m,b,p,r,t=1.,n=10,h=6):
        self.oval(m,p,r if not np.isscalar(r) else [r]*3,b,n,h,t)
    def gem(self,b,p,axis,r,m='glass',h=.49,n=8):
        self.turn('gold',b,p,axis,[(-.22*r,.9*r),(.02*r,1.12*r),(.18*r,1.08*r),(.25*r,.86*r)],n)
        self.turn(m,b,p,axis,[(.15*r,.925*r),(.73*h*r,.78*r),(h*r,.44*r),(h*r,0.)],n)
    def plaque(self,m,b,p,ux,uy,outline,depth,tint=1.,bevel=.08):
        """Faceted low relief over an ordered convex 2-D polygon."""
        shape=np.asarray(outline,float)
        if np.sum(shape[:,0]*np.roll(shape[:,1],-1)-shape[:,1]*np.roll(shape[:,0],-1))<0:shape=shape[::-1]
        c=shape.mean(0)
        axis=np.cross(ux,uy)
        R=np.stack((ux,uy))
        rim=np.concatenate([shape,shape[:1]])
        layers=[(0.,.94),(.18,1.),(.71,1.),(1,1-bevel)]
        pts=np.stack([p+((rim-c)*s+c)@R+axis*depth*d for d,s in layers])
        self.net(m,pts,b,tint)
        idx=np.arange(len(shape))
        for which in [0,-1]:
            f=np.stack((idx,(idx+1)%len(shape),np.full(len(shape),len(shape))),axis=1)
            q=np.vstack([pts[which,:-1],p+c@R+axis*depth*layers[which][0]])
            self.mesh(m,q,f,b,tint,reverse=which==0)
    def strip(self,m,b,pairs,tint=1.,reverse=False):
        self.net(m,np.asarray(pairs),b,tint,wrap=False,reverse=reverse)
