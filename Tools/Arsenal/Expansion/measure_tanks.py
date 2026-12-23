"""Fit audit of the additive apparatus against Yusuf's authored 60 Hz motion.

Only private checks are written. Run in the project Python environment.
"""
from pathlib import Path
import sys,json,hashlib
from collections import Counter
import numpy as np
from scipy.spatial import ConvexHull
from embreex.rtcore_scene import EmbreeScene
from embreex.mesh_construction import TriangleMesh
import siphon_tanks as t
sys.path.insert(0,str(t.PROJECT/'Tools/Arsenal'))
from proof import PORTRAITS
from rigio import Reader,read,qmat,mv,tr,norm,digest,unit,O
from posing import Doll
sys.path.pop(0)

def poses():
    clips=Reader(t.SOURCE/'clips.glb')
    records=read(t.SOURCE/'clips.json')['clips']
    spec=read(t.SOURCE/'grips.json')
    extra=read(t.DEST/'grips.json')
    primary=spec['primary']
    mount=extra['two_tanks']
    assert mount['bone']=='V_P_primary'
    assert spec['sockets']['muzzle']==spec['sockets']['weaponTip']
    assert not (set(extra)-{'sockets'})&set(spec)
    labels=[];trans=[];axes=[];lifts=[];muzzles=[]
    for name,mark in records.items():
        if name=='flask':continue
        end=mark['duration']
        times=np.unique(np.round(np.r_[np.arange(0.,end,1./60.),end,
                        mark.get('contact',0.),mark.get('activeEnd',end)],7))
        d=Doll('alchemist',times).read(clips,name)
        d.fingers()
        hand=d.socket('hand_r',primary['offset'])
        frame=d.world['hand_r']@qmat(primary['rotation'])
        origin=hand+mv(frame,mount['offset'])
        rot=frame@qmat(mount['rotation'])
        lifts.append(np.column_stack([origin[:,1],rot[:,1,:]]))
        positions=np.stack([d.pos[j] for j in d.rig.joints],axis=1)
        world=np.stack([d.world[j] for j in d.rig.joints],axis=1)
        trans.append(mv(tr(rot)[:,None],positions-origin[:,None,:]))
        axes.append(tr(rot)[:,None]@world)
        labels.extend((name,float(sample)) for sample in times)
        muzzle=d.socket('hand_r',spec['sockets']['muzzle']['offset'])
        muzzles.append(mv(tr(rot),muzzle-origin))
    bind=np.stack([d.rig.bind[j] for j in d.rig.joints])
    return (d.rig,bind,np.concatenate(trans),np.concatenate(axes),
            np.concatenate(lifts),np.concatenate(muzzles),labels)

def validate(shape):
    n=0
    pts=[]
    for name,a,f,m in Reader(t.DEST/(shape+'.glb')).meshes():
        n+=len(f)
        p=a['POSITION']
        assert np.isfinite(p).all() and np.max(np.abs(norm(a['NORMAL'])-1.))<1.e-4
        u=a['TEXCOORD_0']
        x,y,z=u[f.T]
        d=y-x;e=z-x
        assert np.abs(d[:,0]*e[:,1]-d[:,1]*e[:,0]).min()>1.e-10
        x,y,z=p[f.T]
        sun=unit(np.cross(y-x,z-x))
        assert (sun*a['NORMAL'][f].mean(1)).sum(-1).min()>-.001,name
        pts.append(p[f])
    return np.concatenate(pts),n

def bodies(rig):
    spec=read(t.SOURCE/'grips.json')
    face=PORTRAITS/'alchemist'/'face.glb'
    mask=read(face.with_suffix('.json'))
    hidden=set(spec['hide'])|set(mask.get('hide',()))
    for key,src in [('base',rig),('dress',Reader(t.SOURCE/'dress.glb')),('head',Reader(face))]:
        assert src.joints==rig.joints
        for name,a,f,m in src.meshes():
            if key=='base' and name in hidden:continue
            pos=a['POSITION'].astype(float)
            joints=a['JOINTS_0'].astype(np.int32)
            w=a['WEIGHTS_0'].astype(float)
            w/=w.sum(axis=1,keepdims=True)
            yield key+'-'+name,pos,joints,w,f
    for k,s in spec.items():
        if not isinstance(s,dict) or not s.get('slot',0)>0:continue
        for _,a,f,_ in Reader(t.SOURCE/(k+'.glb')).meshes():
            j=rig.joints.index(s['bone'])
            pos=(a['POSITION']*s['scale'])@qmat(s['rotation']).T+s['offset']+rig.bind[s['bone']]
            yield k,pos,np.full((len(pos),1),j),np.ones((len(pos),1)),f

def sweep(rig,bind,trans,axes,labels,shapes):
    points=np.concatenate(list(shapes.values())).reshape(-1,3)
    lower=points.min(axis=0)-.00001
    upper=points.max(axis=0)+.00001
    scene=EmbreeScene()
    shape=TriangleMesh(scene,np.ascontiguousarray(points,np.float32),
                       np.arange(len(points),dtype=np.int32).reshape(-1,3))
    assert shape is not None
    geo=np.concatenate([np.full(len(mesh),k) for k,mesh in shapes.items()])
    hits=Counter()
    sample={}
    probed=0
    # Partition the fitted free surfaces into compact patches in bind space.
    # Project the bound of every influencing joint. Their convex hull encloses
    # the four-weight linear blends, even through the bent shoulder.
    for part,p,joints,weights,f in bodies(rig):
        cells=np.floor(p[f].mean(axis=1)/.092).astype(int)
        _,group=np.unique(cells,axis=0,return_inverse=True)
        for g in range(int(group.max())+1):
            rows=f[group==g]
            ids,local=np.unique(rows,return_inverse=True)
            local=local.reshape(-1,3)
            a=p[ids]
            j=joints[ids]
            w=weights[ids]
            low=np.full((len(labels),3),np.inf)
            high=-low
            influences=np.unique(j[w>0.])
            for b in influences:
                live=np.any((j==b)&(w>0.),axis=1)
                q=a[live]-bind[b]
                x=q.min(0);y=q.max(0)
                c=trans[:,b]+mv(axes[:,b],(x+y)*.5)
                d=mv(abs(axes[:,b]),(y-x)*.5)
                low=np.minimum(low,c-d)
                high=np.maximum(high,c+d)
            use=(low<upper).all(axis=1)&(high>lower).all(axis=1)
            if not use.any():continue
            edge=np.unique(np.sort(np.concatenate([local[:,[0,1]],local[:,[1,2]],local[:,[2,0]]]),axis=1),axis=0)
            frames=np.flatnonzero(use)
            for start in range(0,len(frames),30):
                batch=frames[start:start+30]
                xyz=np.zeros((len(batch),len(ids),3))
                for b in influences:
                    amount=(w*(j==b)).sum(axis=1)
                    live=amount>0.
                    xyz[:,live]+=amount[live,None]*(trans[batch,b,None]+(a[live]-bind[b])@tr(axes[batch,b]))
                x=xyz[:,edge[:,0]]
                y=xyz[:,edge[:,1]]
                fi,ei=np.where(((np.minimum(x,y)<upper)&(np.maximum(x,y)>lower)).all(axis=-1))
                if not len(fi):continue
                start_p=np.ascontiguousarray(x[fi,ei],np.float32)
                end_p=np.ascontiguousarray(y[fi,ei],np.float32)
                probed+=len(start_p)
                result=scene.run(start_p,end_p-start_p,dists=np.ones(len(fi),np.float32))
                for i in np.flatnonzero(result>=0):
                    key,sec=labels[batch[fi[i]]]
                    label=' / '.join([part,key,geo[result[i]]])
                    hits[label]+=1
                    sample[label]=(sec,start_p[i].round(4).tolist())
    return dict(edges=probed,contacts=dict(hits),examples=sample)

def main():
    base=digest(t.SOURCE/'grips.json')
    rig,bind,trans,axes,lift,nose,labels=poses()
    summary=dict(base=base,poses=len(labels),clips=len(set(row[0] for row in labels)),
                 shapes={},floor={},muzzle={})
    parts={}
    for key in ('two_tanks','tank_fire','tank_brine'):
        mesh,count=validate(key)
        parts[key]=mesh
        v=mesh.reshape(-1,3)
        boundary=v[ConvexHull(v).vertices]
        lowest=(lift[:,:1]+lift[:,1:]@boundary.T).min(1)
        summary['floor'][key]=[round(float(lowest.min()),6),*labels[lowest.argmin()]]
        summary['shapes'][key]=dict(sha256=digest(t.DEST/(key+'.glb')),triangles=count)
        summary['muzzle'][key]=float((nose[:,1].min()-v[:,1].max()))
    summary['sweep']=sweep(rig,bind,trans,axes,labels,parts)
    assert base==digest(t.SOURCE/'grips.json')
    assert t.CHECK.resolve().is_relative_to(t.HERE.resolve())
    t.CHECK.mkdir(exist_ok=True)
    text=json.dumps(summary,indent=2)
    (t.CHECK/'fit.json').write_text(text+'\n')
    print(text)
    assert min(q[0] for q in summary['floor'].values())>0
    assert not summary['sweep']['contacts']

if __name__=='__main__':main()
