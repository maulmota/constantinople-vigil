"""Fit Irene's moving hem to the leather boots on the exported rig.

The armory rig already swings the folds with the thigh and shin. A turned
ankle or raised heel can reach farther. Cast inward toward the pelvis at
each boot vertex's current height, then gently displace the two adjacent
fold controls. The output is additive motion only. Source files stay intact.
"""
import sys
from pathlib import Path
import hashlib
import json
import numpy as np
from scipy.ndimage import gaussian_filter1d,maximum_filter1d
from embreex.rtcore_scene import EmbreeScene
from embreex.mesh_construction import TriangleMesh
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parents[1]/'Arsenal'))
from posing import Doll,body_skin
from rigio import Reader,OUT,rig,mv,norm,tr,read
SOURCE=OUT/'melodos'
FOLDS=['fold_'+str(j) for j in range(8)]
ANGLE=np.arange(8)*np.pi/4.
RAYS=np.stack([np.sin(ANGLE),np.zeros(8),np.cos(ANGLE)],axis=-1)

def geometry():
    _,panel,tri,_=next(Reader(SOURCE/'dress.glb').meshes())
    keep=panel['POSITION'][:,1]<.953
    tri=np.ascontiguousarray((np.cumsum(keep)-1)[tri[keep[tri].all(-1)]],np.int32)
    rows=np.flatnonzero(keep)
    weights=np.zeros((len(rows),8),dtype='f4')
    jj=panel['JOINTS_0'][rows]
    ww=panel['WEIGHTS_0'][rows].astype(float)
    ww/=np.maximum(1.e-8,ww.sum(-1)[:,None])
    actor=rig('melodos')
    for j,name in enumerate(FOLDS):
        assert actor.parent[name]=='pelvis'
        weights[:,j]=(ww*(jj==actor.joints.index(name))).sum(-1)
    boots=[]
    for k,a,_,_ in actor.meshes():
        if k in ('Cobbler','Hide','Hose'):
            idx=np.flatnonzero(a['POSITION'][:,1]<(.40 if k=='Hide' else .64))
            boots.append((a,idx))
    return panel,rows,tri,weights,boots

def measure(points,faces,origin,direction,radius):
    # The first hit from outside is the visible fold even where the silk
    # doubles over itself. A ray passing below the open hem has no hit.
    scene=EmbreeScene()
    mesh=TriangleMesh(scene,np.ascontiguousarray(points,np.float32),faces)
    hit=scene.run(origin,direction,query='DISTANCE')
    return np.where(hit<1.85,radius+hit-2.,-1.)

def solve(name,clips,data,loop):
    times=max((t for t,_ in clips.tracks(name).values()),key=len)
    d=Doll('melodos',times).read(clips,name)
    panel,rows,faces,weights,boots=data
    def skin(p,idx):
        v=body_skin(d,p,np.arange(d.n),idx)-d.pos['pelvis'][:,None,:]
        return mv(tr(d.world['pelvis'])[:,None],v).astype('f4')
    gown=skin(panel,rows)
    legs=np.concatenate([skin(*layer) for layer in boots],axis=1)
    views=[]
    for v in legs:
        # Only the part below the hip can bear against the hanging skirt.
        # Reject near-axis points to avoid the interior of the boot itself.
        v=v[(v[:,1]<-.16)&(v[:,1]>-.78)]
        c=v*0
        c[:,1]=v[:,1]
        c[:,2]=.016
        vectors=v-c
        radius=norm(vectors)
        select=radius>.17
        outward=vectors[select]/radius[select,None]
        origin=np.ascontiguousarray(c[select]+2*outward,dtype='f4')
        direction=np.ascontiguousarray(-outward,dtype='f4')
        phase=np.arctan2(outward[:,0],outward[:,2])*4/np.pi
        views.append((origin,direction,radius[select],phase))
    controls=np.zeros((d.n,8),float)
    mode='wrap' if loop else 'nearest'
    start=0.
    for step in range(4):
        wanted=np.zeros_like(controls)
        peak=0.
        for i,((origin,direction,radius,phase),pts) in enumerate(zip(views,gown)):
            if not len(radius):continue
            if step:
                pts=pts+weights@(RAYS*controls[i,:,None])
            gap=measure(pts,faces,origin,direction,radius)
            peak=max(peak,gap.max(initial=0.))
            mask=gap>.0005
            if not np.any(mask):continue
            # Silk triangles interpolate between two sector roots. Account
            # for the oblique part of each radial offset on the nearby root.
            delta=np.abs((phase[mask,None]-np.arange(8)+4)%8-4)
            weight=np.clip((1.17-delta)*2.25,0.,1.)
            wanted[i]=np.max((gap[mask,None]+.004)*weight*(1.09+.21*np.minimum(1.,delta)),axis=0)
        if not step:start=peak
        if peak<.0005 or step==3:break
        spread=np.maximum(wanted,.24*(np.roll(wanted,-1,axis=1)+np.roll(wanted,1,axis=1)))
        # A short lead and a longer return prevent a one-tick clothing pop.
        legal=maximum_filter1d(spread,3,axis=0,mode=mode)
        smooth=gaussian_filter1d(legal,1.55,axis=0,mode=mode)
        controls+=np.minimum(.185-controls,np.maximum(smooth,wanted*.97))
        if loop:controls[-1]=controls[0]=np.maximum(controls[0],controls[-1])
        controls=np.ceil(controls*1000.)*.001
    if name=='run_l':
        # The inner edge of the leather cuff swings almost 3 mm farther out
        # halfway between keys 14 and 15. Ease the rear fold in and out over
        # the adjacent samples. This preserves the existing loop seam.
        assert d.n==39 and abs(times[15]-.25)<1.e-5
        controls[13:17,4]+=np.array([.002,.005,.005,.002])
    offsets={str(j):np.rint(1000*col).astype(int).tolist() for j,col in enumerate(controls.T) if np.any(col)}
    return offsets,dict(keys=d.n,beforeMm=round(float(start)*1000.,2),afterMm=round(float(peak)*1000.,2),
                       shiftMm=round(1000.*float(controls.max()),1))

def run(keys):
    path=SOURCE/'clips.glb'
    data=geometry()
    src=Reader(path)
    marks=read(SOURCE/'clips.json')['clips']
    fit=dict(source=hashlib.sha256(path.read_bytes()).hexdigest(),offsets={})
    tests={}
    for name in keys or src.anims:
        delta,check=solve(name,src,data,marks[name].get('loop',False))
        if delta:fit['offsets'][name]=delta
        tests[name]=check
        print(name,check,flush=True)
    if not keys:
        if max(t['afterMm'] for t in tests.values())>1:
            raise ValueError('Inspect boot projection before replacing the fit')
        (HERE/'melodos.json').write_text(json.dumps(fit,separators=(',',':'))+'\n',encoding='utf-8')
        (HERE/'fit.json').write_text(json.dumps(tests,indent=2)+'\n',encoding='utf-8')

if __name__=='__main__':run(sys.argv[1:])
