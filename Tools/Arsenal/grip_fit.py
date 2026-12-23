"""Fit a cylindrical grasp to the full 4-weight hand surface in neutral rig.

All three existing rigs share a rescaled MPFB hand cage. Solve once in the
reference cage, mirror the result, and check both sides of all three exports.
The reference fingers are regularizers, not the collision geometry.
"""
import os
for k in ("OMP_NUM_THREADS","OPENBLAS_NUM_THREADS","MKL_NUM_THREADS"):
    os.environ[k]="1"
import numpy as np
from scipy.optimize import least_squares
from rigio import *

ORDER=["index","middle","ring","pinky","thumb"]
FINGERS=[f"{n}_0{j}_r" for n in ORDER for j in range(1,4)]
REF=manifest("toxotes")["gripPose"]
g=rig("martim")
bind=g.bind["hand_r"]
frame=basis([.33,.48,.81],[-.019,-.049,.095])
center=np.array([-.019,-.049,.095])
p=np.stack([g.bind[j]-bind for j in FINGERS])
ref=np.stack([qmat(REF[j]) for j in FINGERS])
joints=["hand_r"]+FINGERS
rest=np.vstack([np.zeros(3),p])
attrs=next(a for n,a,f,m in g.meshes() if n=="Hands")
# Only the palm and fingers can touch a straight handle. Dropping the forearm
# avoids treating the infinite mathematical cylinder as a haft behind the arm.
eligible=(((attrs["POSITION"]-bind)@frame)[:,2]>-.046)&(attrs["POSITION"][:,0]<-.3)
refs=attrs["POSITION"][eligible]-bind
idx=attrs["JOINTS_0"][eligible]
skin=attrs["WEIGHTS_0"][eligible].astype(float)
skin/=skin.sum(-1,keepdims=True)
jids=np.asarray([joints.index(k) if k in joints else 0 for k in g.joints])[idx]
weights=np.zeros((len(idx),len(joints)))
for i in range(4):
    weights[np.arange(len(idx)),jids[:,i]]+=skin[:,i]
dominant=weights.argmax(1)
# Collapse influences into a sparse set of per-joint vertex slices.
groups=[(j,np.flatnonzero(w>.0001),w[w>.0001]) for j,w in enumerate(weights.T)]
masks=[np.flatnonzero(dominant==i) for i in range(len(joints))]
fingertips=[np.flatnonzero(((dominant-1)//3==i)&(dominant>0)) for i in range(5)]
pads=[i for i in range(len(masks)) if len(masks[i])>=12]

def evaluate(x):
    axis=unit(np.array([x[2],1.,x[3]]))
    axis=frame@axis
    c=center+frame@np.array([x[0]*.01,-.026,x[1]*.01])
    loc=Rotation.from_rotvec(x[4:].reshape(15,3)).as_matrix()@ref
    world=loc.reshape(5,3,3,3).copy()
    world[:,1]=world[:,0]@world[:,1]
    world[:,2]=world[:,1]@world[:,2]
    pos=p.reshape(5,3,3).copy()
    a=np.diff(pos,axis=1)
    pos[:,1]=pos[:,0]+mv(world[:,0],a[:,0])
    pos[:,2]=pos[:,1]+mv(world[:,1],a[:,1])
    R=np.concatenate([I[None,:,:],world.reshape(-1,3,3)])
    t=np.concatenate([O[None,:],pos.reshape(-1,3)])-mv(R,rest)
    vertices=np.zeros_like(refs)
    for j,ix,w in groups:
        vertices[ix]+=(refs[ix]@R[j].T+t[j])*w[:,None]
    q=vertices-c
    radius=norm(q-(q@axis[:,None])*axis)
    return c,axis,loc,radius,pos

def errors(x, target=.0164):
    c,axis,loc,d,pos=evaluate(x)
    d=(d-target)*1000.
    gap=np.array([np.mean(np.partition(d[masks[i]],3)[:3]) for i in pads])
    maxgap=np.array([np.partition(d[ids],4)[4] for ids in fingertips])
    rot=x[4:].reshape(5,3,3)
    # Preserve each digit's individuality. The little finger may shift more
    # than the index. Resolve overclosure before encouraging pad contact.
    regular=rot*np.array([8.,10.,14.])[None,:,None]
    distance=pos-c
    axial=distance@axis
    radial=distance-axial[...,None]*axis
    spread=axial[:4,:]-np.array([.036,.011,-.012,-.034])[:,None]
    collide=np.diff(axial[:4],axis=0)+.016
    joints_gap=norm(radial)-np.array([.027,.025,.025])[None,:]
    return np.r_[1.65*np.minimum(0.,d+.88),
                 1.37*np.maximum(0.,gap-1.4),
                 1.84*np.maximum(0.,maxgap-.74),
                 1.14*np.maximum(0.,joints_gap[:4,1:]*1000.-3.).flatten(),
                 3.*np.minimum(0.,joints_gap[:4]*1000.+4.).flatten(),
                 225*spread.flatten(),
                 580*np.maximum(0.,collide).flatten(),
                 regular.flatten(),8*x[2:4],1.5*(x[:2]-[1.3,1.25])]

def solve():
    trial=np.r_[1.35,1.2,.02,.05,np.zeros(45)]
    bounds=np.r_[3.,3.,.38,.38,np.full(45,.76)]
    for target in [.011,.0164]:
        result=least_squares(lambda x:errors(x,target),trial,bounds=(-bounds,bounds),max_nfev=55,
                             ftol=1e-6,xtol=1e-6,verbose=1)
        trial=result.x
        c,axis,loc,d,pos=evaluate(trial)
        print("Center",c,"axis",axis,"skin min mm",1000*d.min(),"deep",np.sum(d<target-.003))
        print("pad radii in mm",np.round([d[masks[i]].min()*1000. for i in pads],2))
    mirror=np.diag([-1.,1.,1.])
    rotations={j:quat(q).round(8).tolist() for j,q in zip(FINGERS,loc)}
    rotations.update({j[:-1]+"l":quat(mirror@q@mirror).round(8).tolist() for j,q in zip(FINGERS,loc)})
    write(HERE/"grasp.json",dict(center=c.round(8).tolist(),axis=axis.round(8).tolist(),
                                gripPose=rotations,source=digest(model_path("martim"))))

if __name__=="__main__":
    solve()
