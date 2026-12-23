"""Motion capture takes as plain world-space signals at 60 Hz.

Metres, Y up, +Z forward, +X the performer's left, matching the fighters.
CMU: mocap.cs.cmu.edu, free to use in products. BVH conversion by B. Hahne.
Rotations are changes from the performer's own upright T-pose, so they can be
applied to any rig whose bind pose stands upright and faces +Z.

    python takes.py sheet 02_07 out.png --every .25 [--from 2 --to 6]
"""
import argparse
from functools import lru_cache
from pathlib import Path
import numpy as np
from scipy.ndimage import gaussian_filter1d
from scipy.spatial.transform import Rotation

HERE=Path(__file__).resolve().parent
CMU=HERE/'Sources/cmu'
UNIT=.0254/.45

NAMES={'Hips':'pelvis','LowerBack':'spine_01','Spine':'spine_02','Spine1':'spine_03','Neck1':'neck_01','Head':'head',
       'LeftShoulder':'clavicle_l','LeftArm':'upperarm_l','LeftForeArm':'lowerarm_l','LeftHand':'hand_l',
       'RightShoulder':'clavicle_r','RightArm':'upperarm_r','RightForeArm':'lowerarm_r','RightHand':'hand_r',
       'LeftUpLeg':'thigh_l','LeftLeg':'calf_l','LeftFoot':'foot_l','LeftToeBase':'ball_l',
       'RightUpLeg':'thigh_r','RightLeg':'calf_r','RightFoot':'foot_r','RightToeBase':'ball_r'}
BONES=[('pelvis','spine_03'),('spine_03','neck_01'),('neck_01','head'),('spine_03','upperarm_l'),('upperarm_l','lowerarm_l'),
       ('lowerarm_l','hand_l'),('spine_03','upperarm_r'),('upperarm_r','lowerarm_r'),('lowerarm_r','hand_r'),
       ('pelvis','thigh_l'),('thigh_l','calf_l'),('calf_l','foot_l'),('foot_l','ball_l'),
       ('pelvis','thigh_r'),('thigh_r','calf_r'),('calf_r','foot_r'),('foot_r','ball_r')]

class Take:
    """pos[bone] (N,3) and rot[bone] (N,3,3), all in world space."""
    def __init__(self,name,pos,rot,rate=60.):
        self.name,self.pos,self.rot,self.rate=name,pos,rot,rate
        self.n=len(next(iter(pos.values())))
        self.t=np.arange(self.n)/rate

    def cut(self,a,b,*,center=True,face=None):
        """A segment in seconds. Optionally turn it so the chest line faces +Z."""
        i=np.arange(int(round(a*self.rate)),min(self.n,int(round(b*self.rate))+1))
        pos={k:v[i].copy() for k,v in self.pos.items()}
        rot={k:v[i].copy() for k,v in self.rot.items()}
        if face is not None:
            turn=Rotation.from_euler('y',face,degrees=True).as_matrix()
            pos={k:v@turn.T for k,v in pos.items()}
            rot={k:turn@v for k,v in rot.items()}
        if center:
            o=.5*(pos['foot_l'][0]+pos['foot_r'][0])*[1,0,1]
            pos={k:v-o for k,v in pos.items()}
        return Take(self.name,pos,rot,self.rate)

    def mirror(self):
        swap=lambda k:k[:-1]+('r' if k[-1]=='l' else 'l') if k[-2:] in ('_l','_r') else k
        m=np.array([-1.,1.,1.])
        return Take(self.name+'~',{swap(k):v*m for k,v in self.pos.items()},
                    {swap(k):v*m*m[:,None] for k,v in self.rot.items()},self.rate)

@lru_cache(None)
def cmu(name,smooth=.6):
    with open(CMU/(name+'.bvh')) as f:
        header=[]
        for line in f:
            if 'Frame Time' in line:break
            header.append(line.split())
        data=np.loadtxt(f)
    pos={};rot={};stack=[];offset=None;i=0
    raw=data[:1].copy()
    # Row 0 is the T-pose. Keep it as the reference, then resample 120 to 60.
    body=np.r_[data[:1],data[1::2]]
    for w in header:
        if not w:continue
        if w[0] in ('ROOT','JOINT','End'):stack.append(w[1])
        elif w[0]=='}':stack.pop()
        elif w[0]=='OFFSET':offset=np.array(w[1:],float)*UNIT
        elif w[0]=='CHANNELS':
            k=stack[-1]
            n=int(w[1])
            assert w[-3:]==['Zrotation','Yrotation','Xrotation'],w
            local=Rotation.from_euler('ZYX',body[:,i+n-3:i+n],degrees=True).as_matrix()
            if n==6:
                pos[k]=body[:,i:i+3]*UNIT
                rot[k]=local
            else:
                p=stack[-2]
                pos[k]=pos[p]+(rot[p]@offset)
                rot[k]=rot[p]@local
            i+=n
    P={};R={}
    for a,b in NAMES.items():
        q=rot[a]@rot[a][0].T
        P[b]=gaussian_filter1d(pos[a][1:],smooth,axis=0)
        R[b]=q[1:]
    ground=min(np.percentile(P['ball_l'][:,1],2),np.percentile(P['ball_r'][:,1],2))
    for k in P:P[k]=P[k]-[0,ground,0]
    return Take(name,P,R)

MANNY=HERE/'Sources/manny'
UE={'pelvis':'pelvis','spine_01':'spine_02','spine_02':'spine_03','spine_03':'spine_05','neck_01':'neck_01','head':'head'}

@lru_cache(None)
def manny(name,root=True):
    """Epic's template capture. Unreal licence, Unreal projects only.

    root=True keeps the travel of the root bone, so feet stay put in the world.
    """
    import json
    d=json.loads((MANNY/(name+'.json')).read_text())
    raw=np.array(d['frames']).reshape(len(d['frames']),-1,7)
    bind=np.array(d['bind']).reshape(-1,7)
    idx={b:i for i,b in enumerate(d['bones'])}
    M=np.eye(3)[[0,2,1]]
    if not root:
        pass
    P={};R={}
    for b in list(NAMES.values()):
        i=idx[UE.get(b,b)]
        P[b]=raw[:,i,:3]@M.T*.01
        q=Rotation.from_quat(raw[:,i,3:]).as_matrix()@Rotation.from_quat(bind[i,3:]).as_matrix().T
        R[b]=M@q@M.T
    t=Take(name,P,R)
    t.root=raw[:,idx['root'],:3]@M.T*.01
    t.bind={b:bind[idx[UE.get(b,b)],:3]@M.T*.01 for b in NAMES.values()}
    return t

def facing(take,window=slice(None)):
    f=take.rot['spine_03'][window][:,:,2].mean(0)
    return np.degrees(np.arctan2(f[0],f[2]))

def sheet(take,out,every=.25,a=0.,b=None,view=35,cell=(150,190)):
    from PIL import Image,ImageDraw
    b=take.t[-1] if b is None else b
    ids=np.unique(np.clip(np.round(np.arange(a,b,every)*take.rate).astype(int),0,take.n-1))
    cols=12
    rows=int(np.ceil(len(ids)/cols))
    im=Image.new('RGB',(cols*cell[0],rows*cell[1]),(24,25,29))
    d=ImageDraw.Draw(im)
    s=cell[1]/2.25
    for j,i in enumerate(ids):
        ox=(j%cols+.5)*cell[0]
        oy=(j//cols+1)*cell[1]-14
        base=take.pos['pelvis'][i]*[1,0,1]
        turn=Rotation.from_euler('y',-view,degrees=True).as_matrix()
        def at(k):
            p=turn@(take.pos[k][i]-base)
            return ox-p[0]*s*-1.,oy-p[1]*s-p[2]*s*.13
        d.line([(ox-50,oy),(ox+50,oy)],fill=(60,62,70))
        for u,v in BONES:
            c=(120,190,255) if v.endswith('_l') else (255,150,90) if v.endswith('_r') else (230,230,230)
            d.line([at(u),at(v)],fill=c,width=3)
        x,y=at('head')
        d.ellipse([x-7,y-14,x+7,y],outline=(240,240,240),width=2)
        # A stub shows the direction in which the right hand would point a tool.
        h=take.pos['hand_r'][i]
        d.text((ox-cell[0]/2+4,oy-cell[1]+16),f'{take.t[i]:.2f}',fill=(255,225,140))
    im.save(out)
    print(out,im.size,take.t[-1])

if __name__=='__main__':
    ap=argparse.ArgumentParser()
    ap.add_argument('mode')
    ap.add_argument('take')
    ap.add_argument('out')
    ap.add_argument('--every',type=float,default=.25)
    ap.add_argument('--from',dest='a',type=float,default=0.)
    ap.add_argument('--to',dest='b',type=float)
    ap.add_argument('--view',type=float,default=35.)
    q=ap.parse_args()
    sheet(manny(q.take) if q.take.startswith('M') else cmu(q.take),q.out,q.every,q.a,q.b,q.view)
