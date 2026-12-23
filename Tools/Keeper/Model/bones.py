"""Keeper body frame and contact dimensions. Metres, Y up and Z forward."""
from form import *
from scipy.spatial.transform import Rotation
from functools import lru_cache
from studio import smooth,easy,saturate,noise

DEPLOYED=BASE==ROOT/'Tools/Keeper/Model'
BANK=(BASE.parent if DEPLOYED else BASE)/'Models'
REVIEW=ROOT/'Saved/Next/Keeper/Model' if DEPLOYED else BASE
I=np.eye(3)
SIDES=(('R',-1),('L',1))
CENTER=v(.013,2.705,.182)
HEAD=CENTER+v(.021,.262,.508)
BROW=rot(12,18,-5.7)
FACE_MARK=v(0,.041,.257)
CHEST_MARK=v(0,-.354,.404)
HIP=v(-.024,1.55,-.155)
BASE_HEM=v(-.024,.225,-.155)
GLOVE=v(-.943,1.200,.525)
LEFT=v(.903,1.381,.865)
STAND=.152
KNEE=.143
THIGH=.844
SHIN=.812
UPPER=.869
FORE=.849
WALK=2.4
RETREAT=2.875
GLANCE=65.
SWEEP=72.
SWEEP_TICKS=22
NAMES=('keeper_sweep','keeper_tamp','keeper_oil','keeper_snuff','keeper_open','keeper_loss')
CLOCKS=dict(zip(NAMES,[(72,22,72),(78,8,76),(84,25,84),(108,1,119),(60,18,36),(75,6,78)]))
STANDARD={'idle':(240,True),'walk':(60,True),'walk_f':(60,True),'keeper_draw':(120,True),
        'spawn':(108,False),'hit_light':(21,False),'hit_heavy':(39,False),
        'staggered':(180,False),'stagger':(180,False),'death':(153,False),'executed':(113,False)}
PANEL_PAIRS=(('shutter','breast'),('sash','waist'),('hem','skirt'))
def rx(a):return rot(x=a)
def ry(a):return rot(y=a)
def rz(a):return rot(z=a)
def hand_bind(s):return GLOVE if s<0 else LEFT
def shoulder(s):return CENTER+v(.617*s,.039*s,.026)
def wrist(s):return v(s*.164,-.042,-.070)
def ankle(s):return v(s*.338,STAND,.047*s-.012)
def hip(s):return v(s*.338,HIP[1],ankle(s)[2]-.143)
def leg(s,a=None,c=None):
    if a is None:a=hip(s)
    if c is None:c=ankle(s)
    return a,hinge(a,c,Z,THIGH,SHIN),c
def sleeve(s,a=None,w=None,pole=None):
    if a is None:a=shoulder(s)
    if w is None:w=hand_bind(s)+wrist(s)
    if pole is None:pole=v(s,-.166,-.625)
    return a,hinge(a,w,pole,UPPER,FORE),w
def knuckle(j,h):
    a=(.255,1.45,2.685)[h]
    return v(.052*cos(a),(j-1.5)*.048,.052*sin(a))
def mount() -> object:
    return {key:Y*offset for key,offset in MARKS.items()}

def build_joints(r):
    # Panel parents follow the skirt, middle and breast independently.
    # Each child has an identity rest matrix in its local parent frame.
    for name,c in [('skirt',BASE_HEM),('waist',HIP),('breast',CENTER),('gaze',HEAD)]:
        r.bone(name,'root',c)
    for panel,anchor in PANEL_PAIRS:
        for k,s in SIDES:r.bone(panel+k,anchor,r.pivots[anchor])
    r.bone('head','gaze',HEAD)
    r.bone('glint','head',HEAD+BROW@FACE_MARK)
    r.bone('lining','skirt',BASE_HEM)
    r.socket('head','head',BROW@v(0,.044,.083))
    r.socket('face','head',BROW@FACE_MARK)
    r.socket('gaze','gaze')
    r.socket('glint','glint')
    r.socket('chest','breast',CHEST_MARK)
    r.socket('slit','waist',v(0,.124,.387))
    # Constant-radius sweeps are interpolated as arcs all the way down
    # to subframes. The support hand shares the drive when closed.
    r.bone('axis','root',O)
    for k,s in SIDES:
        a,b,w=sleeve(s)
        r.bone('upper'+k,'breast',a)
        r.bone('fore'+k,'upper'+k,b)
        r.bone('hand'+k,'axis',hand_bind(s))
        r.socket('hand'+k,'hand'+k)
        r.socket('wrist'+k,'hand'+k,wrist(s))
        r.socket('cuff'+k,'fore'+k,w-b)
        r.socket('elbow'+k,'fore'+k)
        r.socket('shoulder'+k,'upper'+k)
        a,b,c=leg(s)
        r.bone('thigh'+k,'waist',a)
        r.bone('calf'+k,'thigh'+k,b)
        r.bone('foot'+k,'calf'+k,c)
        r.bone('knee'+k,'calf'+k,b)
        r.socket('knee'+k,'knee'+k,-KNEE*Y)
        r.socket('foot'+k,'foot'+k,-STAND*Y)
        r.bone('tassel'+k,'skirt',BASE_HEM+v(s*.672,.204,-.23))
        r.bone('gather'+k,'skirt',BASE_HEM+v(s*.338,.342,.176))
    # The support hand opens from the gripping position without a replacement mesh.
    for j in range(4):
        parent='handL'
        for h in range(3):
            key=f'digit{j}_{h}'
            r.bone(key,parent,LEFT+knuckle(j,h))
            parent=key
    r.bone('thumbL','handL',LEFT+v(.121,-.053,-.025))
    r.bone('snuffer','handR',GLOVE)
    for key,offset in mount().items():r.socket(key,'snuffer',offset)
    r.socket('weaponBase','snuffer')
    r.socket('weaponTip','snuffer',2.80*Y)

class Frame:
    def __init__(self,r):
        self.r=r
        self.m={None:I}
        self.p={None:O}
        self.set('root')
    def set(self,key,pos=None,basis=None,turn=I,delta=O):
        parent=self.r.parents[key]
        local=self.r.pivots[key]-self.r.pivots.get(parent,O)
        self.p[key]=self.p[parent]+self.m[parent]@(local+delta) if pos is None else pos
        self.m[key]=self.m[parent]@turn if basis is None else basis

def link_pose(old,now):
    a,b,c=old;p,q,j=now
    z0=unit(np.cross(b-a,c-b));z=unit(np.cross(q-p,j-q))
    return frame(q-p,z)@frame(b-a,z0).T,frame(j-q,z)@frame(c-b,z0).T

def check_rig():
    r=studio.Sculpture('keeper',4.)
    build_joints(r)
    return r
