"""The Sounder of the Bosporus. Metres in the Vigil +Y-up, +Z-forward frame."""
from pathlib import Path
import sys, warnings
from math import pi, tau, sin, cos, asin, atan2, sqrt, radians, degrees
from functools import lru_cache
import numpy as np
from scipy.spatial.transform import Rotation
from scipy.interpolate import PchipInterpolator

HERE = Path(__file__).resolve().parent
UNREAL = next(a for a in HERE.parents if (a/'Tools'/'Monsters'/'studio.py').is_file())
MODEL_BANK = UNREAL/'Tools'/'Foundry'/'Models'
PROOF = UNREAL/'Saved'/'Next'/'Sounder'/'Proof'
sys.path.insert(0,str(UNREAL/'Tools'/'Monsters'))
import studio as host
from studio import grid, smooth, easy, unit, mix, rot, vec, curve, pulse, linear, saturate
sys.path.pop(0)

X,Y,Z = np.eye(3)
O = np.zeros(3)
I = np.eye(3)
V = lambda *p: np.asarray(p,dtype=float)
norm = lambda x: np.linalg.norm(x,axis=-1)
rx = lambda a: rot(x=a)
ry = lambda a: rot(y=a)
rz = lambda a: rot(z=a)
SIDES=(('R',-1),('L',1))
HEIGHT=3.50
LOCK_X,LOCK_Y,LOCK_Z=.825,1.04,.18
OUTBOARD, INBOARD, GRIP=2.35,.70,.535
GOAL_X=2.60
GOAL_Z=LOCK_Z+sqrt(OUTBOARD**2-LOCK_Y**2-(GOAL_X-LOCK_X)**2)
TOUCH=degrees(asin(-LOCK_Y/OUTBOARD))
CATCH=degrees(atan2(GOAL_X-LOCK_X,GOAL_Z-LOCK_Z))
SCULL=degrees(asin((.42-LOCK_Y)/OUTBOARD))
ARC=sqrt(OUTBOARD**2-(.42-LOCK_Y)**2)
WALK_TIME,SPEED=1.50,2.40
THWART=V(0,.887,-.445)
NECK=V(0,2.275,-.46)
KEEL=V(0,.026,.04)
BOW=V(0,.31,1.39)
PENNANT=1.035
V_DEPTH=.482
REST=(70.,-12.,12.)
UPPER=.711
FORE=.745
ACTIONS={
    'sounder_port':(1250,150,100),
    'sounder_starboard':(1250,150,100),
    'sounder_port_end':(1250,150,1600),
    'sounder_starboard_end':(1250,150,1600),
    'sounder_breaker':(1400,150,1200),
    'sounder_scull':(1050,500,1200),
}
STATES=[('idle',3.6,True),('walk',WALK_TIME,True),('spawn',1.5,False),
        ('hit_light',.3,False),('hit_heavy',.55,False),('staggered',2.2,True),
        ('death',1.5,False),('executed',1.3,False)]
# These coordinates lie on the outline, not just the blade's bounding box.
BLADE={
    'blade':V(0,OUTBOARD,0),
    'heel': V(0,1.565,-.092),
    'ridge':V(0,1.59,.237),
    'top':V(0,2.208,.315),
}

def pointing(y,front):
    y=unit(np.asarray(y))
    x=unit(np.cross(y,front))
    assert norm(x)>.99
    return np.stack((x,y,np.cross(x,y)),axis=1)

def polar(a):
    return vec(np.sin(a),0.,np.cos(a))

def lock(s):
    return V(s*LOCK_X,LOCK_Y,LOCK_Z)

def mast(s):
    return V(s*.831,2.868,-1.068)

def shoulder(s):
    return V(s*.438,2.055,-.47)

def shaft(s,theta,elevation,feather=0):
    a,b=radians(theta),radians(elevation)
    axis=V(s*sin(a)*cos(b),sin(b),cos(a)*cos(b))
    return pointing(axis,Y)@ry(s*feather)

def grip(s,frame):
    return lock(s)-frame[:,1]*GRIP

def joint(a,goal,pole):
    direction=unit(goal-a)
    distance=norm(goal-a)
    if distance>UPPER+FORE+.00001 or distance<abs(UPPER-FORE)-.00001:
        raise ValueError(('Outside pilot arm reach',distance,a,goal))
    along=(UPPER**2+distance**2-FORE**2)/(2.*distance)
    reach=sqrt(max(0.,UPPER**2-along**2))
    offset=unit(pole-direction*np.dot(direction,pole))
    return a+along*direction+offset*reach

def palm(s,axis,elbow,hand):
    return pointing(axis,elbow-hand)

def bind(s):
    return shaft(s,*REST)

def seat(r):
    r.bone('keel','root',KEEL)
    r.bone('pilot','keel',THWART)
    r.bone('head','pilot',NECK)
    r.bone('mantle','pilot',V(0,1.934,-.768))
    for k,s in SIDES:
        a=shoulder(s)
        b=grip(s,bind(s))
        mid=joint(a,b,V(.92*s,-.18,-.63))
        r.bone('upper'+k,'pilot',a)
        r.bone('lower'+k,'upper'+k,mid)
        r.bone('hand'+k,'lower'+k,b)
        r.bone('oar'+k,'keel',lock(s))
        r.bone('yoke'+k,'keel',lock(s))
        r.bone('vane'+k,'keel',mast(s))
        for i in range(3):
            name='sail'+k+str(i)
            parent='vane'+k if not i else 'sail'+k+str(i-1)
            r.bone(name,parent,mast(s)-Y*(i*V_DEPTH/3.))
        r.bone('tail'+k,'keel',V(s*.453,1.695,-1.291))
        r.socket('hand'+k,'hand'+k)
        r.socket('grip'+k,'oar'+k,-bind(s)[:,1]*GRIP)
        r.socket('lock'+k,'keel',lock(s)-KEEL)
        for name,p in BLADE.items():
            r.socket(name+k,'oar'+k,bind(s)@p)
        r.socket('vane'+k,'vane'+k,X*(s*PENNANT))
    r.socket('head','head',V(0,.366,.217))
    r.socket('chest','pilot',V(0,.973,.223))
    r.socket('keel','keel')
    r.socket('bow','keel',BOW-KEEL)

class Boat(host.Sculpture):
    def __init__(self):
        super().__init__('sounder',HEIGHT)
        seat(self)
    def stud(self,m,b,at,axis,r,h,n=10,tint=1.):
        up=Y if abs(np.dot(Y,unit(axis)))<.88 else Z
        self.lathe(m,[[-h*.27,r*.82],[h*.19,r],[h*.75,.77*r],[h,0]],b,n,tint,at,pointing(axis,up))
    def band(self,m,b,p,a,rad,width,n=14,tint=1.,relief=.006):
        up=Y if abs(np.dot(Y,unit(a)))<.88 else Z
        d=width*.5
        inner=rad-relief
        self.lathe(m,[[-d,inner],[-.72*d,rad],[.72*d,rad],[d,inner]],b,n,tint,p,pointing(a,up))
    def triangles(self):
        return sum(len(p[-1]) for group in self.parts.values() for p in group)
    def strand(self,m,b,a,z,radius,count,width,rotation=0.,tint=.91):
        a,z=np.asarray(a),np.asarray(z)
        axis=unit(z-a)
        ref=X if abs(axis@X)<.82 else Y
        orient=pointing(axis,ref)
        u=np.linspace(0,1,round(abs(count)*11.)+1)
        p=polar(u*tau*count+rotation)*radius+vec(0,u*norm(z-a),0)
        self.sweep(m,p@orient.T+a,width,b,tint,n=5)
