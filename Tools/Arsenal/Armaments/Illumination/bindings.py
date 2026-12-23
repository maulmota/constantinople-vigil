"""Independent texture and UV checks for the illuminated weapon kits."""
from __future__ import annotations
from pathlib import Path
import argparse
import hashlib
import json
import sys

import numpy as np
import atlas

HERE=Path(__file__).resolve().parent
PROJECT=next(p for p in HERE.parents if (p/'Tools/Portraits/portrait_gltf.py').is_file())
STAGE=PROJECT/'Saved/Next/Armaments'
sys.path.insert(0,str(PROJECT/'Tools/Portraits'))
from portrait_gltf import Model

EXPECTED={
    'martim_mattock':{'mattock_inlay','hammered_steel','olive_wood'},
    'toxotes_crossbow':{'stock_inlay','olive_wood'},
    'kandelaptes_codex':{'cover','folio_left','folio_right'},
}


def stamped(model,m,receipt):
    p=m['pbrMetallicRoughness']
    slots={'albedo':p['baseColorTexture'],'orm':p['metallicRoughnessTexture'],
           'normal':m['normalTexture'],'emissive':m['emissiveTexture']}
    assert m['occlusionTexture']['index']==slots['orm']['index']
    assert slots['normal']['scale']==receipt['factors']['normalScale']
    for field in ('baseColorFactor','metallicFactor','roughnessFactor'):
        assert p[field]==receipt['factors'][field]
    assert m['emissiveFactor']==receipt['factors']['emissiveFactor']
    for key,slot in slots.items():
        raw,mime=model.texture(slot['index'])
        assert mime=='image/png'
        assert hashlib.sha256(raw).hexdigest()==receipt['sha256'][key+'.png'],key


def clearance(model,p,facing,side):
    # Shoot an orthographic array from the outside. Trace the opposite face too
    # so a reversed cheek, buried engraving or misplaced nail cannot slip by.
    ymin,zmin=np.min(p[:,1:],axis=0)
    ymax,zmax=np.max(p[:,1:],axis=0)
    y=np.linspace(ymin,ymax,57)[1:-1]
    z=np.linspace(zmin,zmax,211)[1:-1]
    rows=np.zeros((len(y),len(z)),dtype=bool)
    centre=np.array([facing,ymin,zmin])
    for mesh in model.meshes:
        data,faces=model.surface(mesh)
        t=data['POSITION'][faces].astype(float)
        t[:,:,0]*=side
        # Atlas artwork is checked against every other front-facing fragment.
        t=t[(t[:,:,0].max(1)>centre[0]+.00001)&(t[:,:,1].max(1)>ymin)&
            (t[:,:,1].min(1)<ymax)&(t[:,:,2].max(1)>zmin)&(t[:,:,2].min(1)<zmax)]
        for tri in t:
            _,y0,z0=np.min(tri,axis=0)
            _,y1,z1=np.max(tri,axis=0)
            yl,yh=np.searchsorted(y,[y0,y1])
            zl,zh=np.searchsorted(z,[z0,z1])
            if yl>=yh or zl>=zh:
                continue
            a,b,c=tri
            axes=np.stack([b[1:]-a[1:],c[1:]-a[1:]],axis=1)
            if abs(np.linalg.det(axes))<1.e-14:
                continue
            inv=np.linalg.inv(axes)
            u,v=np.meshgrid(y[yl:yh]-a[1],z[zl:zh]-a[2],indexing='ij')
            r=inv[0,0]*u+inv[0,1]*v
            s=inv[1,0]*u+inv[1,1]*v
            x=(1.-r-s)*a[0]+r*b[0]+s*c[0]
            hidden=(r>=0.)&(s>=0.)&(r+s<=1.)&(x>facing+.00001)
            rows[yl:yh,zl:zh]|=hidden
    return dict(rays=int(rows.size),obstructed=int(rows.sum()),hidden_percent=round(100*float(rows.mean()),3))


def cheek(model,p,n,t,uv):
    results={}
    for s in (-1,1):
        side=p[:,0]*s>0.
        pts=p[side]
        assert len(pts)>4
        triangles=p[t[side[t].all(1)]]
        nx=np.cross(triangles[:,1]-triangles[:,0],triangles[:,2]-triangles[:,0])[:,0]
        panel=uv[side]
        width=np.ptp(pts[:,2])
        height=np.ptp(pts[:,1])
        reads_right=np.corrcoef(panel[:,0],-s*pts[:,2])[0,1]>.999
        upright=np.corrcoef(panel[:,1],-pts[:,1])[0,1]>.999
        assert reads_right and upright, 'Mirrored or upside-down inscription'
        value=dict(winding_error=int(np.sum(nx*s<=0.)),normal_error=int(np.sum(n[side,0]*s<.99)),
                   width_mm=round(float(width*1000),1),height_mm=round(float(height*1000),1),
                   upright=True,left_to_right=True)
        value.update(clearance(model,pts,s*float(pts[:,0].mean()),s))
        results['negative_X' if s<0 else 'positive_X']=value
    return results


def mesh_report(path,receipt):
    model=Model(path)
    report={}
    for part in model.meshes:
        m=model.material(part)
        if m['name']!='Vigil Illumination':
            continue
        stamped(model,m,receipt)
        a,t=model.surface(part)
        p,n,uv=a['POSITION'],a['NORMAL'],a['TEXCOORD_0']
        assert np.isfinite(np.hstack((p,n,uv))).all()
        assert np.allclose(np.linalg.norm(n,axis=1),1.,atol=.0001)
        count=np.zeros(len(t),int)
        for key,region in receipt['regions'].items():
            lo,hi=np.asarray(region['uv']).reshape(2,2)
            inside=((uv>=lo-1.e-7)&(uv<=hi+1.e-7)).all(1)
            match=inside[t].all(1)
            if not np.any(match):
                continue
            count+=match
            patch=t[match]
            coords=uv[patch]*receipt['size_px']
            area=np.linalg.det(coords[:,1:]-coords[:,0:1])*.5
            value=dict(triangles=len(patch),collapsed_uv=int(np.sum(np.abs(area)<1.e-7)),
                       area_px=round(float(np.sum(abs(area),dtype=float)),3),
                       positive_uv=int(np.sum(area>0)),negative_uv=int(np.sum(area<0)))
            if key.endswith('_inlay'):
                active,idx=np.unique(patch,return_inverse=True)
                value.update(cheek(model,p[active],n[active],idx.reshape(-1,3),uv[active]))
            if key.startswith('folio_') or key=='cover':
                value['physical_extent_mm']=[round(float(x*1000),2) for x in np.ptp(p[patch.reshape(-1)],axis=0)]
            report[key]=value
        assert np.all(count==1), f'{path} contains a triangle that crosses a UV gutter'
    if not report:
        return None
    return {'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'regions':report}


def check_toolwork(folder,missing):
    """Verify wood and forged steel where they have a dedicated second atlas."""
    supported={'olive_wood':(0,0,1024,256),'hammered_steel':(0,256,512,512)}
    requested=missing.intersection(supported)
    if not requested:
        return {}
    model=Model(folder/'primary.glb')
    found={}
    for part in model.meshes:
        material=model.material(part)
        if material['name']!='Vigil Toolwork':
            continue
        pbr=material['pbrMetallicRoughness']
        assert material['occlusionTexture']['index']==pbr['metallicRoughnessTexture']['index']
        assert material['normalTexture']['scale']==.78
        layers=(pbr['baseColorTexture'],pbr['metallicRoughnessTexture'],material['normalTexture'])
        assert len({layer['index'] for layer in layers})==3
        for layer in layers:
            assert model.pixels(layer['index']).shape==(1024,1024,3)
        attrs,faces=model.surface(part)
        uv=attrs['TEXCOORD_0']*1024.
        assert np.isfinite(uv).all()
        for key in requested:
            x,y,w,h=supported[key]
            inside=((uv>=[x+6,y+6])&(uv<=[x+w-6,y+h-6])).all(1)
            tris=faces[inside[faces].all(1)]
            if not len(tris):
                continue
            coords=uv[tris]
            area=np.linalg.det(coords[:,1:]-coords[:,0:1])*.5
            found[key]=dict(material='Vigil Toolwork',triangles=len(tris),
                            collapsed_uv=int(np.sum(abs(area)<1.e-7)),
                            area_px=round(float(np.sum(abs(area),dtype=float)),3),
                            positive_uv=int(np.sum(area>0)),negative_uv=int(np.sum(area<0)))
    return found


def inspect(folder,receipt):
    active=set()
    models={}
    for path in sorted(folder.glob('*.glb')):
        if path.name=='clips.glb':
            continue
        item=mesh_report(path,receipt)
        if item:
            models[path.name]=item
            active.update(item['regions'])
    relocated=check_toolwork(folder,EXPECTED[folder.name]-active)
    if relocated:
        models['primary.glb']['regions'].update(relocated)
        active.update(relocated)
    assert EXPECTED[folder.name].issubset(active),f'{folder.name} is missing {EXPECTED[folder.name]-active}'
    return models


if __name__=='__main__':
    ap=argparse.ArgumentParser()
    default=HERE.parent/'Arsenal/out' if HERE==STAGE/'Illumination' else PROJECT/'Tools/Arsenal/out'
    ap.add_argument('--folder',type=Path,default=default)
    ap.add_argument('--sets',nargs='+',choices=tuple(EXPECTED),default=list(EXPECTED))
    ap.add_argument('--review',action='store_true',help='Report in-progress kits without saving a release receipt')
    args=ap.parse_args()
    receipt=atlas.audit(HERE)
    assert receipt==json.loads((HERE/'atlas.json').read_text(encoding='utf8'))
    results={}
    issues=[]
    for kit in args.sets:
        results[kit]=inspect(args.folder/kit,receipt)
        for file,model in results[kit].items():
            for region,metrics in model['regions'].items():
                print(kit,file,region,metrics)
                if metrics['collapsed_uv']:
                    issues.append((kit,file,region,'collapsed UVs'))
                for side in ('negative_X','positive_X'):
                    if side in metrics:
                        r=metrics[side]
                        if r['winding_error'] or r['normal_error'] or r['hidden_percent']>2.:
                            issues.append((kit,file,region,side))
    if issues:
        print('Review requested',issues)
        if not args.review:
            raise ValueError('Exported geometry needs attention')
    if not args.review and set(args.sets)==set(EXPECTED):
        out=STAGE/'Illumination/Checks'
        out.mkdir(parents=True,exist_ok=True)
        record=dict(textures=receipt['sha256'],kits=results)
        (out/'bindings.json').write_text(json.dumps(record,indent=2)+'\n',encoding='utf8')
