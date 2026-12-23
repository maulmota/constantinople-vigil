"""Measure the exported GLB at animation keys and adjacent key midpoints."""
from collections import defaultdict
from scipy.spatial import ConvexHull
from casting import *
import bell
sys.path.insert(0,str(HERE.parent/'Arsenal'))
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

def shell_gap(points):
    """Distance in cylindrical coordinates to the bell's unbroken profile."""
    coords=np.stack([points[...,1],norm(points[...,[0,2]])],-1)
    dist=line_gap(coords[...,None,:],bell.WIDTH[None,:-1],bell.WIDTH[None,1:]).min(-1)
    inside=(coords[...,0]>=bell.WIDTH[0,0])&(coords[...,0]<=bell.WIDTH[-1,0])&(
        coords[...,1]<bell.radius(coords[...,0]))
    return np.where(inside,-dist,dist)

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

    def in_bell(self,points):
        return np.einsum('tij,t...i->t...j',self.m['bell'],points-self.p['bell'].reshape(
                           self.n,*([1]*(points.ndim-2)),3))+BELL_AXIS

    def floor(self,skin):
        return {key:(self.m[key][:,1,:]@v.T+self.p[key][:,1,None]).min(1)
                for key,v in skin.hulls.items()}

    def bracer(self,skin):
        """Inspect forearm skin vertices against the turned grip and pommel.

        The cylindrical envelope starts outside the closed fist, excluding
        the mechanical wrist coupler, which is intended to join the palm.
        """
        contact=[]
        v=skin.vertices['lowerR']
        for i in range(0,self.n,32):
            sl=slice(i,i+32)
            p=np.einsum('txj,kj->tkx',self.m['lowerR'][sl],v)
            p+=self.p['lowerR'][sl,None]-self.p['handR'][sl,None]
            local=np.einsum('tij,tki->tkj',self.m['handR'][sl],p)
            x,y,z=local.transpose(2,0,1)
            radius=np.interp(y,[-.456,-.455,-.444,-.420,-.373,-.331,-.292,-.247,
                                 -.205,-.179,.165,.19,.23,.26,.326,.45,.95],
                                [0.,.024,.054,.084,.104,.096,.09,.083,.07,.06,
                                 .06,.079,.079,.084,.081,.072,.063])
            active=((y<-.195)&(y>=-.456))|((y>.212)&(y<=.95))
            contact.extend(np.where(active,np.hypot(x,z)-radius,np.inf).min(1))
        return np.asarray(contact)

    def clearances(self):
        ha=self.socket('handR')
        head=self.socket('mallet_head')
        axis=unit(head-ha)
        elbow=self.p['lowerR']
        other=self.p['lowerL']
        beads=np.array([-.403,-.36,-.295,-.224,.227,.29,.4,.61,.858,1.,1.21,1.415,1.51,1.81])
        radii=np.array([.086,.104,.083,.070,.069,.08,.065,.067,.067,.058,.112,.145,.186,.315])
        shaft=ha[:,None,:]+axis[:,None,:]*beads[None,:,None]
        outer=shell_gap(self.in_bell(shaft))-radii
        shoulder=self.p['upperL']
        return dict(hammer_shell=outer.min(1),
                    shoulder_head=line_gap(self.socket('head'),shoulder,other)-.419,
                    reverse_fist=line_gap(self.socket('handL'),elbow,ha)-.327)

class Skin:
    def __init__(self,folder):
        root=folder/'bellfounder'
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
            assert np.allclose(attrs['WEIGHTS_0'][:,0],1.)
            ids=attrs['JOINTS_0'][:,0]
            for j in np.unique(ids):
                name=self.glb.joints[j]
                self.vertices[name].append(attrs['POSITION'][ids==j]-self.glb.bind[name])
                if name in ('bell','mallet_head'):
                    active=(ids[indices]==j).all(1)
                    self.triangles[name].append(attrs['POSITION'][indices[active]]-self.glb.bind[name])
            self.tris+=len(indices)
        self.vertices={k:np.concatenate(g) for k,g in self.vertices.items()}
        self.triangles={k:np.concatenate(g) for k,g in self.triangles.items()}
        for k,v in self.vertices.items():
            hull=ConvexHull(v)
            self.hulls[k]=v[hull.vertices]
        assert self.tris==self.meta['triangles']
        assert set(self.glb.anims)==set(self.meta['clips'])
        assert all(s['bone'] in self.glb.joints for s in self.meta['sockets'].values())

def diagnostics(folder):
    skin=Skin(folder)
    for label in skin.glb.anims:
        c=Motion(skin,label)
        def lowest(d):
            name=min(d,key=lambda k:d[k].min())
            return '%s %5.1f @%.3f'%(name,1000.*d[name].min(),c.t[d[name].argmin()])
        def fastest():
            key=max(c.velocity,key=lambda k:np.max(c.velocity[k]))
            return '%s %5.1f @%.3f'%(key,c.velocity[key].max(),c.t[::2][c.velocity[key].argmax()])
        print('%-15s floor %-25s twist %-25s'%(label,lowest(c.floor(skin)),fastest()))
        print('   '+' '.join('%s %.1f @%.3f'%(key,1000.*values.min(),c.t[values.argmin()]) for key,values in c.clearances().items()))
        for key in ['lowerR','lowerL']:
            elbow=c.p[key]
            print('  ',key,'height',np.round([elbow[:,1].min(),elbow[:,1].max()],3),
                  'at %.3fs'%(c.t[elbow[:,1].argmax()]),'peak rotation',round(float(c.velocity[key].max()),3))

if __name__=='__main__':
    diagnostics(PROOF/'Study')
