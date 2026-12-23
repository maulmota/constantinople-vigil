"""Small variable-width ring and ribbon builder in eye-centred millimetres."""
from types import SimpleNamespace
import numpy as np
from scipy.interpolate import CubicSpline
from scipy.sparse import csr_matrix
from scipy.sparse.csgraph import connected_components
from groom import Scalp

X,Y,Z=np.eye(3)
TAU=2.*np.pi
EYES={'niketas':1633.,'irene':1594.}
def unit(v):
    return v/np.maximum(1.e-10,np.linalg.norm(v,axis=-1,keepdims=True))

def fade(x):
    t=np.clip(x,0.,1.)
    return t*t*(3.-2.*t)

def islands(d,f):
    n=len(d['POSITION'])
    a=csr_matrix((np.ones(f.size),(f.ravel(),np.roll(f,1,axis=1).ravel())),shape=(n,n))
    n,ix=connected_components(a,directed=False)
    return [np.flatnonzero(ix==i) for i in range(n)]

def path(nodes,count):
    p=np.asarray(nodes,dtype=float)
    s=np.r_[.0,np.cumsum(np.linalg.norm(np.diff(p,axis=0),axis=1))]
    return CubicSpline(s,p,bc_type='natural')(np.linspace(0.,s[-1],count))

def frame(p,axis):
    """Parallel transport over the strand. The ribbon never looks at camera."""
    t=unit(np.gradient(p,axis=0))
    axis=np.asarray(axis,float)
    if abs(axis@t[0])>.94:axis=np.eye(3)[np.argmin(abs(t[0]))]
    a=np.empty_like(p)
    a[0]=unit(axis-t[0]*(axis@t[0]))
    for i in range(1,len(t)):
        v=t[i-1]+t[i]
        a[i]=a[i-1]-v*((a[i-1]@t[i])/max(.0001,1.+t[i]@t[i-1]))
    return t,unit(a),unit(np.cross(t,a))

def scalp(base,name):
    d,_=base.surface(name.title()+'_Skin')
    return Scalp(SimpleNamespace(name=name,local=d['POSITION']*100.-[0.,EYES[name]*.1,0.]))

class Loom:
    def __init__(self,base,name,part,keep=None):
        d,f=base.surface(name.title()+'_'+part)
        self.shift=np.array([0.,EYES[name],0.])
        self.head=base.joints.index('head')
        self.rng=np.random.default_rng({'niketas':4577,'irene':17633}[name]+len(part))
        self.start=0
        self.basis={k:[] for k in d}
        self.index=[]
        self.d=d;self.f=f
        if keep is None:keep=np.ones(len(d['POSITION']),bool)
        if keep.any():
            assert not (keep[f].any(axis=1)&~keep[f].all(axis=1)).any()
            ids,tri=np.unique(f[keep[f].all(axis=1)],return_inverse=True)
            for k in self.basis:self.basis[k].append(d[k][ids].copy())
            self.start=len(ids)
            self.index.append(tri.reshape(-1,3))
        self.orig=self.start
        self.rejected=0

    def sheet(self,p,n,uv,col,strict=False):
        r,c=p.shape[:2]
        length=r*c
        a=(np.arange(r-1)[:,None]*c+np.arange(c-1)[None,:]).reshape(-1,1)
        ix=(a+[0,1,c,c,1,c+1]).reshape(-1,3)
        pos=p.reshape(-1,3)
        normals=unit(n.reshape(-1,3))
        q=pos[ix]
        cr=np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0])
        valid=((unit(cr)*normals[ix].mean(axis=1)).sum(axis=1)>.03)&(np.linalg.norm(cr,axis=1)>.0009)
        if not valid.all():
            self.rejected+=1
            if strict:raise ValueError(f"Folded section {min((unit(cr)*normals[ix].mean(axis=1)).sum(axis=1)):.5g}")
            return False
        rgb=np.broadcast_to(col,p.shape).reshape(-1,3)
        data={'POSITION':(pos+self.shift)*.001,'NORMAL':normals,'TEXCOORD_0':uv.reshape(-1,2),
              'COLOR_0':np.c_[rgb,np.ones(length)],'JOINTS_0':np.tile([self.head,0,0,0],(length,1)),
              'WEIGHTS_0':np.tile([1.,0.,0.,0.],(length,1))}
        for key in self.basis:self.basis[key].append(data[key].astype(self.d[key].dtype))
        self.index.append(ix+self.start)
        self.start+=length
        return True

    def tube(self,p,axis,radii,tint,*,sides=5,flat=.78,turn=None,uv_span=.58):
        t,a,b=frame(p,axis)
        count=len(p)
        angle=np.linspace(0.,TAU,sides+1)[None,:,None]
        if turn is not None:angle=angle+np.asarray(turn).reshape(-1,1,1)
        row=np.linspace(0.,1.,count)[:,None]
        dx=np.cos(angle)*a[:,None]
        dy=np.sin(angle)*b[:,None]
        # A tight return bend cannot carry the same section as a long wave.
        distance=np.maximum(1.e-7,np.linalg.norm(np.gradient(p,axis=0),axis=1))
        limit=distance/np.maximum(1.e-6,np.linalg.norm(np.gradient(t,axis=0),axis=1))
        radius=np.minimum(np.broadcast_to(radii,(count,)),limit*.78)
        u=self.rng.uniform(.03,.95)
        st=np.stack(np.broadcast_arrays(u+np.linspace(0.,uv_span,sides+1),row*.87),axis=2)
        n=unit(dx+dy/flat)
        for k in (1.,.84,.6,.38,.24):
            shell=p[:,None]+k*radius[:,None,None]*(dx+flat*dy)
            if self.sheet(shell,n,st,tint):return k
        return 0.

    def fibre(self,p,axis,w,tint):
        t,a,b=frame(p,axis)
        p=np.stack((p-b*w[:,None],p+b*w[:,None]),axis=1)
        n=np.repeat(a[:,None],2,axis=1)
        offset=self.rng.uniform(.02,.96)
        tex=np.stack(np.broadcast_arrays([offset,offset+.009],np.linspace(.02,.95,len(p))[:,None]),axis=2)
        return self.sheet(p,n,tex,tint)

    def result(self):
        attrs={k:np.concatenate(v) for k,v in self.basis.items()}
        f=np.concatenate(self.index)
        assert self.start==len(attrs["POSITION"])==len(np.unique(f))
        return attrs,f
