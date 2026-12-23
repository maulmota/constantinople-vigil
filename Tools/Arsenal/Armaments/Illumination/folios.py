"""Trace the installed leaves in hand space, including the covers, glass and trim."""
from pathlib import Path
from hashlib import sha256
import argparse
import json
import sys
import numpy as np
from scipy.spatial.transform import Rotation

HERE=Path(__file__).resolve().parent
PROJECT=next(p for p in HERE.parents if (p/'Tools/Portraits/portrait_gltf.py').exists())
STAGE=PROJECT/'Saved/Next/Armaments'
sys.path.insert(0,str(PROJECT/'Tools/Portraits'))
from portrait_gltf import Model


def attachments(src):
    config=json.loads((src/'grips.json').read_text(encoding='utf8'))
    frames={}
    for k,prop in config.items():
        if not isinstance(prop,dict) or 'bone' not in prop:
            continue
        node=np.eye(4)
        if k!='primary':
            node[:3,:3]=Rotation.from_quat(prop['rotation']).as_matrix()*np.array(prop['scale'])
            node[:3,3]=prop['offset']
            node=frames[prop['bone'].removeprefix('V_P_')]@node
        frames[k]=node
    return frames


def transformed(p,node):
    return p@node[:3,:3].T+node[:3,3]


def raster(points,faces,xs,zs,side):
    """Recover the exact surface depth at each sample on a grid in the panel plane."""
    depth=np.full((len(zs),len(xs)),-np.inf)
    p=points[faces].copy()
    p[:,:,1]*=side
    keep=((np.max(p[:,:,0],axis=1)>=xs[0])&(np.min(p[:,:,0],axis=1)<=xs[-1])&
          (np.max(p[:,:,2],axis=1)>=zs[0])&(np.min(p[:,:,2],axis=1)<=zs[-1]))
    for tri in p[keep]:
        xmin,_,zmin=np.min(tri,axis=0)
        xmax,_,zmax=np.max(tri,axis=0)
        l,r=np.searchsorted(xs,[xmin,xmax])
        lo,hi=np.searchsorted(zs,[zmin,zmax])
        if r<=l or hi<=lo:
            continue
        a,b,c=tri
        u=b-a
        v=c-a
        det=u[0]*v[2]-u[2]*v[0]
        if abs(det)<1.e-13:
            continue
        x=xs[l:r][None,:]-a[0]
        z=zs[lo:hi][:,None]-a[2]
        i=(v[2]*x-v[0]*z)/det
        j=(u[0]*z-u[2]*x)/det
        y=a[1]+i*u[1]+j*v[1]
        hit=(i>=-1.e-8)&(j>=-1.e-8)&(i+j<=1.+1.e-8)
        view=depth[lo:hi,l:r]
        np.maximum(view,y,out=view,where=hit)
    return depth


def patches(src,frames):
    parts=[]
    for key in frames:
        raw=Model(src/(key+'.glb'))
        for name in raw.meshes:
            values,tris=raw.surface(name)
            paper=raw.material(name)['name']=='Vigil Illumination'
            parts.append((key,values,tris,paper))
    return parts


def page(parts,frames,target,step=1.):
    side=1 if target.startswith('folio') else -1
    reader=np.linalg.inv(frames[target])
    a,t=next((a,t) for k,a,t,stamp in parts if k==target and stamp)
    p,n,uv=a['POSITION'],a['NORMAL'],a['TEXCOORD_0']
    # Looking along -Y at the open book, the reader's horizontal is -X and up is +Z.
    assert np.all(n[:,1]*side>.96)
    assert np.corrcoef(-side*p[:,0],uv[:,0])[0,1]>.999
    assert np.corrcoef(-p[:,2],uv[:,1])[0,1]>.999
    assert np.sign(np.mean(p[:,0]))==(1 if target.endswith('L') else -1)
    def spacing(col):
        low,high=np.min(p[:,col]),np.max(p[:,col])
        count=round((high-low)*1000./step)
        return low+(np.arange(count)+.5)*(high-low)/count
    x,z=spacing(0),spacing(2)
    front=raster(p.astype(float),t,x,z,side)
    assert np.all(np.isfinite(front))
    occluded=np.zeros(front.shape,bool)
    all_hits={}
    inner=np.zeros(front.shape,bool)
    boundary=round(15./step)
    inner[boundary:-boundary,boundary:-boundary]=True
    # The cover's carrying grip overlaps the watercourse but must clear its stone.
    cabochon=(x[None,:]-x.mean())**2+z[:,None]**2<=.010**2
    for key,a,tri,is_illumination in parts:
        if key==target and is_illumination:
            continue
        local=transformed(a['POSITION'],reader@frames[key])
        if (side*local[:,1]).max()<front.min():
            continue
        obstruction=raster(local,tri,x,z,side)
        delta=obstruction-front
        cover=delta>.00001
        if cover.any():
            occluded|=cover
            all_hits[key]=dict(count=int(cover.sum()),inner_count=int((cover&inner).sum()),
                               max_ahead_mm=round(float(delta.max()*1000),3))
    result=dict(sample_count=front.size,inner_samples=int(inner.sum()),
                hidden=int(occluded.sum()),inner_hidden=int((occluded&inner).sum()),
                centre_hidden=int((occluded&cabochon).sum()),
                percent_obstructed=round(100*float(occluded.mean()),3),
                hidden_by=all_hits)
    print(target,result,flush=True)
    return result


def inspect(src,step=1.):
    frames=attachments(src)
    data=patches(src,frames)
    result={k:page(data,frames,k,step) for k in ('folioL','folioR','coverL','coverR')}
    inputs={x.name:sha256(x.read_bytes()).hexdigest() for x in sorted(src.glob('*.glb')) if x.name!='clips.glb'}
    inputs['grips.json']=sha256((src/'grips.json').read_bytes()).hexdigest()
    return dict(rig='neutral',all_grades=True,sample_step_mm=step,inset_mm=15.,
                panels=result,inputs=inputs)


if __name__=='__main__':
    ap=argparse.ArgumentParser()
    default=HERE.parent/'Arsenal/out' if HERE==STAGE/'Illumination' else PROJECT/'Tools/Arsenal/out'
    ap.add_argument('--root',type=Path,default=default)
    ap.add_argument('--step',type=float,choices=(.5,1.,2.),default=1.)
    ap.add_argument('--review',action='store_true')
    args=ap.parse_args()
    report=inspect(args.root/'kandelaptes_codex',args.step)
    if not args.review:
        for panel,line in report['panels'].items():
            if panel.startswith('folio'):
                assert not line['inner_hidden'] and line['percent_obstructed']<2.5
            else:
                assert not line['centre_hidden'] and line['percent_obstructed']<12.
            assert not any(k.startswith('glass') for k in line['hidden_by'])
        out=STAGE/'Illumination/Checks'
        out.mkdir(parents=True,exist_ok=True)
        (out/'folios.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf8')
