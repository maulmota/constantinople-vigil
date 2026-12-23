"""Measure the exported GLB at animation keys and adjacent key midpoints."""
from collections import defaultdict
from scipy.spatial import ConvexHull
from marine import *
sys.path.insert(0,str(UNREAL/'Tools'/'Arsenal'))
from rigio import Reader, read, digest
sys.path.pop(0)

def mv(m,x):
    return np.einsum('...ij,...j->...i',m,x)

def dot(a,b):
    return np.einsum('...i,...i->...',a,b)

def line_gap(points,start,end):
    p=points-start
    axis=end-start
    return norm(p-axis*(saturate(dot(p,axis)/dot(axis,axis))[...,None]))

def surface_error(point,triangles):
    """Unsigned socket-to-surface distance. Include edges and vertex regions."""
    near=triangles[norm(triangles-point).min(1)<.24]
    a,b,c=np.moveaxis(near,1,0)
    n=unit(np.cross(b-a,c-a))
    inside=np.ones(len(a),bool)
    edges=np.full(len(a),np.inf)
    for start,end in [(a,b),(b,c),(c,a)]:
        inside&=dot(np.cross(end-start,point-start),n)>=0
        edges=np.minimum(edges,line_gap(point,start,end))
    return float(np.where(inside,abs(dot(n,point-a)),edges).min())

class Motion:
    def __init__(self,skin,label,midpoints=True):
        clip=skin.glb.tracks(label)
        base=next(iter(clip.values()))[0]
        self.label=label
        self.mark=skin.meta['clips'][label]
        self.schema=skin.meta['sockets']
        self.t=np.linspace(0,self.mark['duration'],len(base)*2-1 if midpoints else len(base))
        assert np.allclose(base,np.linspace(0,self.mark['duration'],len(base)),atol=.00001)
        assert np.all(np.diff(base)>0)
        self.m,self.p,self.velocity={},{},{}
        self.n=len(self.t)
        for bone in skin.glb.joints:
            parent=skin.glb.parent.get(bone)
            tag=(bone,'rotation')
            turn=np.broadcast_to(I,(self.n,3,3))
            if tag in clip:
                u,q=clip[tag]
                np.testing.assert_array_equal(u,base)
                assert np.max(abs(norm(q)-1.))<.00001
                product=dot(q[1:],q[:-1])
                assert np.min(product)>=-1.e-6
                self.velocity[bone]=np.rad2deg(np.arccos(np.clip(product,-1.,1.))*2.)
                if midpoints:
                    data=np.zeros((self.n,4))
                    data[::2]=q
                    data[1::2]=unit(q[:-1]+q[1:])
                    q=data
                turn=Rotation.from_quat(q).as_matrix()
            tag=(bone,'translation')
            offset=skin.glb.local[bone]
            if tag in clip:
                u,x=clip[tag]
                np.testing.assert_array_equal(u,base)
                offset=x
                if midpoints:
                    offset=np.zeros((self.n,3))
                    offset[::2]=x
                    offset[1::2]=(x[1:]+x[:-1])*.5
            self.p[bone]=self.p.get(parent,O)+mv(self.m.get(parent,I),offset)
            self.m[bone]=self.m.get(parent,I)@turn
            if self.p[bone].ndim==1:self.p[bone]=np.broadcast_to(self.p[bone],(self.n,3))

    def socket(self,label):
        obj=self.schema[label]
        return self.p[obj['bone']]+self.m[obj['bone']]@obj['offset']

    def floor(self,skin):
        return {key:(self.m[key][:,1,:]@v.T+self.p[key][:,1,None]).min(1)
                for key,v in skin.hulls.items()}

class Skin:
    def __init__(self,folder):
        root=folder/'sounder'
        self.glb=Reader(root/'model.glb')
        self.meta=read(root/'model.json')
        self.sha=digest(self.glb.path)
        self.vertices=defaultdict(list)
        self.triangles=defaultdict(list)
        self.hulls={}
        self.tris=0
        for key,attrs,indices,mat in self.glb.meshes():
            assert all(np.all(np.isfinite(x)) for x in attrs.values())
            assert np.max(abs(norm(attrs['NORMAL'])-1.))<.00001
            assert np.max(indices)<len(attrs['POSITION'])
            assert np.min(indices)>=0 and np.min(attrs['JOINTS_0'])>=0
            assert np.max(attrs['JOINTS_0'])<len(self.glb.joints)
            assert np.allclose(attrs['WEIGHTS_0'].sum(1),1.)
            assert np.min(attrs['WEIGHTS_0'])>=0
            ids=np.take_along_axis(attrs['JOINTS_0'],np.argmax(attrs['WEIGHTS_0'],axis=1)[:,None],axis=1).ravel()
            for j in np.unique(ids):
                name=self.glb.joints[j]
                self.vertices[name].append(attrs['POSITION'][ids==j]-self.glb.bind[name])
                if name in ('oarR','oarL','keel'):
                    active=(ids[indices]==j).all(1)
                    self.triangles[name].append(attrs['POSITION'][indices[active]]-self.glb.bind[name])
            self.tris+=len(indices)
        self.vertices={k:np.concatenate(g) for k,g in self.vertices.items()}
        self.triangles={k:np.concatenate(g) for k,g in self.triangles.items()}
        for k,v in self.vertices.items():
            hull=ConvexHull(v,qhull_options='QJ')
            self.hulls[k]=v[hull.vertices]
        assert self.tris==self.meta['triangles']
        assert set(self.glb.anims)==set(self.meta['clips'])
        assert all(s['bone'] in self.glb.joints for s in self.meta['sockets'].values())

