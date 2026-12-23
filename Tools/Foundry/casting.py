"""Local foundry for the Vigil Bellfounder. Distance units are metres.

The character faces +Z. His hammer side (anatomical right) is negative X.
Only generation and proof scripts use Python. Unreal reads a regular skinned GLB.
"""
from pathlib import Path
import sys
from math import pi, tau, sin, cos, sqrt, radians, degrees
from functools import lru_cache
import numpy as np
from scipy.spatial.transform import Rotation
from scipy.interpolate import PchipInterpolator

HERE = Path(__file__).resolve().parent
OUTPUT = HERE/'Models'
PROOF = HERE.parents[1]/'Saved'/'Next'/'Foundry'
sys.path.insert(0, str(HERE.parent/'Monsters'))
import studio as host
from studio import Sculpture, grid, smooth, easy, unit, mix, rot, vec, curve, pulse, linear, saturate
sys.path.pop(0)

X,Y,Z = np.eye(3)
O = np.zeros(3)
I = np.eye(3)
V = lambda *p: np.asarray(p,float)
norm = lambda x: np.linalg.norm(x,axis=-1)
rx = lambda a:rot(x=a)
ry = lambda a:rot(y=a)
rz = lambda a:rot(z=a)

HEIGHT = 4.12
LIP_Y, LIP_RADIUS = 1.30, 1.10
BELL_AXIS = V(0,2.87,0)
CHASSIS = V(0,1.21,0)
MASK = V(0,3.355,.219)
MALLET_LENGTH = 1.81
BULB = .315
GRIP_R = V(-1.81,1.62,.439)
STRIKE_YAW = -58.
WALK_TIME, SPEED = 1.0, 2.2
ACTIONS = {
    'foundry_toll': (1500,100,100),
    'foundry_echo': (1350,100,950),
    'foundry_sweep': (1000,350,900),
    'foundry_crush': (1250,150,1200),
}
SUPPORT = { 'R': V(-.64,.19,.092), 'L': V(.64,.19,-.085) }
SIDES = [('R',-1),('L',1)]

def pointing(y,front):
    """Frame with Y parallel to y and +Z in the plane of y and front."""
    y=unit(np.asarray(y))
    x=unit(np.cross(y,front))
    assert norm(x)>.99
    return np.stack([x,y,np.cross(x,y)],axis=1)

def polar(angle):
    a=np.asarray(angle)
    return vec(np.sin(a),0.,np.cos(a))

def lathe_frame(a):
    return ry(degrees(a))

def hinge_rig(r):
    r.bone('chassis','root',CHASSIS)
    r.bone('yoke','chassis',BELL_AXIS)
    r.bone('bell','yoke',BELL_AXIS)
    r.bone('rim','bell',V(0,LIP_Y,0))
    r.bone('pendulum','bell',V(0,2.40,0))
    r.bone('fire','bell',V(0,1.98,0))
    r.bone('mask','yoke',MASK)
    r.bone('nimbus','mask',MASK)
    r.bone('jaw','mask',MASK+V(0,-.098,.087))
    for k,s in SIDES:
        r.bone('ear'+k,'mask',MASK+V(.287*s,-.052,.012))
        r.bone('thigh'+k,'chassis',V(s*.466,1.21,0))
        r.bone('shin'+k,'thigh'+k,V(s*.630,.689,-.525))
        r.bone('foot'+k,'shin'+k,SUPPORT[k])
        r.bone('upper'+k,'yoke',V(s*.96,2.732,0))
        r.bone('lower'+k,'upper'+k,V(s*1.96,2.285,-.555))
        r.bone('hand'+k,'lower'+k,GRIP_R*V(-s,1,1))
    r.bone('mallet_head','handR',GRIP_R+MALLET_LENGTH*Y)
    r.bone('hammer_contact','mallet_head',GRIP_R+MALLET_LENGTH*Y)
    for i in range(3):
        r.bone('tine'+str(i),'handL',r.pivots['handL']+V((i-1)*.111,-.11,.014))
    # The rim plane moves with the bell, independently of the crossbar.
    r.socket('head','mask',[0,.012,.123])
    r.socket('chest','bell',[0,-.614,.484])
    r.socket('rim','rim')
    r.socket('rimRight','rim',-X*LIP_RADIUS)
    r.socket('rimFront','rim',Z*LIP_RADIUS)
    r.socket('crack','bell',polar(.468)*.863+Y*(1.533-BELL_AXIS[1]))
    r.socket('clapper','pendulum',[0,-1.385,0])
    r.socket('furnace','fire',[0,-.22,.113])
    r.socket('weaponBase','handR',[0,-.456,0])
    r.socket('weaponTip','mallet_head',[0,BULB,0])
    r.socket('mallet_head','mallet_head')
    r.socket('strike','hammer_contact',Y*BULB)
    for k,s in SIDES:
        r.socket('hand'+k,'hand'+k)
        r.socket('foot'+k,'foot'+k,[0,-.19,.045])

class Casting(Sculpture):
    def __init__(self,preview=False):
        super().__init__('bellfounder',HEIGHT)
        self.preview=preview
        hinge_rig(self)
        # Preview casts can be fitted before all patina maps are ready.
        if not preview:
            from Mask.patina import cast
            for key in ('patinated','chased'):
                self.textures[key]=cast(key)
        self.material('bell metal','B48655',.83,.60,None if preview else 'patinated')
        self.material('raised gilding','FED077',.83,.60,None if preview else 'chased')
        self.material('verdigris','4A8780',.65,.73,None if preview else 'patinated')
        self.material('kiln iron','514D4D',.65,.66,None if preview else 'patinated')
        self.material('soot','271E20',.38,.81,None if preview else 'patinated')
        self.material('polished mask','DF9950',.75,.57,None if preview else 'chased')
        self.material('copper','C05D3D',.71,.64,None if preview else 'patinated')
        self.material('smouldering','D44614',.28,.79,glow=('FA4917',1.6),double=True)
        self.material('live coals','FFC766',.1,.45,glow=('FF9B32',4.3),double=True)
        self.material('lapis','1A5369',.46,.38,None if preview else 'chased')
        for mat in self.materials.values():
            if 'normalTexture' in mat:mat['normalTexture']['scale']=.46

    def tally(self):
        return sum(sum(len(x[-1]) for x in parts) for parts in self.parts.values())

    def facet(self,m,b,base,tip,wide,rise,side=X,depth=.030,shade=1.,swell=.44):
        """Forged diamond leaf with four bevels, a raised midrib and a dark heel."""
        base,tip=np.asarray(base,float),np.asarray(tip,float)
        axis=unit(tip-base)
        side=np.asarray(side,float)
        side=unit(side-axis*np.dot(side,axis))
        front=unit(np.cross(side,axis))
        c=mix(base,tip,swell)
        p=np.stack([base,c+wide*side,tip,c-wide*side,
                    c+front*rise,c-front*depth])
        faces=[[0,1,4],[1,2,4],[2,3,4],[3,0,4],[1,0,5],[2,1,5],[3,2,5],[0,3,5]]
        # Independent normals retain a crisp bevel when the leaf is only a
        # few pixels wide at gameplay camera distance.
        f=np.asarray(faces)
        self.mesh(m,p[f].reshape(-1,3),np.arange(24).reshape(-1,3),b,
                  (np.asarray([.91,1,.82,.69,.61,.53,.4,.49])[:,None]*shade).repeat(3,1).ravel())

    def stud(self,m,b,center,normal,radius=.022,lift=.009,shade=1.,n=8):
        """Low rivet formed with a visible sheared heel and a shallow dome."""
        normal=unit(normal)
        frame=pointing(normal,X if abs(normal[0])<.85 else Z)
        self.lathe(m,[[-.006,radius*.8],[lift*.25,radius],[lift*.86,radius*.7],[lift,0]],
                   b,n,shade,loc=center,rotation=frame)

    def collar(self,m,b,a,direction,radius,height,shade=1.,n=14):
        a=np.asarray(a,float)
        d=unit(direction)
        frame=pointing(d,Z if abs(d[2])<.78 else X)
        self.lathe(m,[[-height*.5,radius*.82],[-height*.35,radius],
                     [height*.33,radius],[height*.5,radius*.87]],
                   b,n,shade,loc=a,rotation=frame)

    def save_to(self,folder=OUTPUT):
        old=host.OUT
        try:
            host.OUT=folder
            self.save()
        finally:host.OUT=old
