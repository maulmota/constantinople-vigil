"""Optional rigid mesh interference inspection. The deliverable has no Embree dependency."""
import itertools
from inspection import *
from embreex.rtcore_scene import EmbreeScene
from embreex.mesh_construction import TriangleMesh

def packed(x):return np.ascontiguousarray(x.reshape(-1,3),'f4')

class Fixtures:
    def __init__(self,s):
        self.skin=s
        self.scenes={}
        self.edges={}
        self.boxes={k:(v.min(0),v.max(0)) for k,v in s.hulls.items()}
    def scene(self,k):
        if k not in self.scenes:
            e=EmbreeScene()
            triangles=self.skin.triangles[k]
            obj=TriangleMesh(e,packed(triangles),np.arange(len(triangles)*3,dtype='i4').reshape(-1,3))
            self.scenes[k]=(e,obj)
        return self.scenes[k][0]
    def segments(self,k):
        if k not in self.edges:
            v=self.skin.triangles[k]
            verts,ids=np.unique(v.reshape(-1,3),axis=0,return_inverse=True)
            ids=ids.reshape(-1,3)
            ix=np.unique(np.sort(np.stack([ids,np.roll(ids,1,1)],axis=2).reshape(-1,2),axis=1),axis=0)
            a,b=verts[ix[:,0]],verts[ix[:,1]]
            line=b-a
            valid=length(line)>.000001
            self.edges[k]=(a[valid],line[valid])
        return self.edges[k]
    def hits(self,m,a,b,indices=None):
        # Every edge of a is transformed into the coordinate frame of b.
        # The ray parameter 1 is exactly the other end of the edge.
        R=np.swapaxes(m.m[b],1,2)
        rot=R@m.m[a]
        shift=mv(R,m.p[a]-m.p[b])
        low,high=self.boxes[b]
        idx=np.arange(m.n) if indices is None else np.asarray(indices)
        x=rot[idx]@self.skin.hulls[a].T+shift[idx,:,None]
        visible=((x.max(2)>=low)&(x.min(2)<=high)).all(1)
        src=self.scene(b)
        p,d=self.segments(a)
        count=np.zeros(m.n,'i4')
        for n in range(0,np.sum(visible),max(1,160000//len(p))):
            batch=idx[visible][n:n+max(1,160000//len(p))]
            rs=rot[batch].transpose(0,2,1)
            org=p@rs+shift[batch,None,:]
            end=d@rs
            t=src.run(packed(org),packed(end),query='DISTANCE').reshape(len(batch),-1)
            count[batch]=((t>.000001)&(t<.999999)).sum(1)
        return count
    def crosses(self,m,a,b,indices=None):
        return self.hits(m,a,b,indices)+self.hits(m,b,a,indices)
    def inspect(self,m,aa,bb,indices=None,both=False):
        for a,b in itertools.product(aa,bb):
            if a==b:continue
            x=(self.crosses if both else self.hits)(m,a,b,indices)
            if np.max(x):
                idx=np.flatnonzero(x)
                yield a,b,int(idx[0]),int(idx[-1]),int(idx.size),int(x.argmax()),int(x.max())

def report(s):
    from measure import BLADE
    f=Fixtures(s)
    rule={
      'blade_and_limbs':(list(BLADE),'handR handL foreR foreL upperR upperL crankR crankL ratchet underframe thorax escapement mask calfR calfL footR footL kneeCapR kneeCapL skirtR skirtL'.split()),
      'face_and_orbits':('circle0 circle1 circle2 sun moon occultor drop sunSpindle moonSpindle'.split(),['mask']),
      'ring_and_bracket':('circle0 circle1 circle2'.split(),'neckA neckB throat upperR upperL'.split()),
      'gripping_hands':(['handR','handL'],'ratchet escapement underframe thorax star0 star1 star2 aperture0 aperture1 aperture2 aperture3'.split())
    }
    shots={}
    for label in s.meta['clips']:
        m=Motion(s,label,False)
        rows={}
        for group,(a,b) in rule.items():
            hits=list(f.inspect(m,a,b,both=True))
            rows[group]=dict(comparisons=len(a)*len(b)*m.n,crossings=hits)
        shots[label]=dict(ticks=m.n,results=rows)
        print(label,[item for r in rows.values() for item in r['crossings']],flush=True)
    total=sum(x['comparisons'] for r in shots.values() for x in r['results'].values())
    crossings=sum(len(x['crossings']) for r in shots.values() for x in r['results'].values())
    return dict(model_sha256=s.sha,method='Bidirectional edge versus triangle at every authored tick. Tested groups only.',
           groups=rule,pair_samples=total,intersecting_pair_clips=crossings,clips=shots)

if __name__=='__main__':
    from measure import BANK,OUT,save_json
    result=report(Skin(BANK))
    save_json(OUT/'clearance.json',result)
    print(result['pair_samples'],'comparisons,',result['intersecting_pair_clips'],'intersections')
