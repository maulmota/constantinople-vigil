"""Build independently reviewable portrait candidates from approved V8 overlays."""
from copy import deepcopy
import argparse
import hashlib
import json
import os
from pathlib import Path
import sys

sys.dont_write_bytecode=True
HERE=Path(__file__).resolve().parent
GAME=next(p for p in HERE.parents if (p/"Tools/Portraits/portrait_gltf.py").exists())
if str(GAME/"Tools"/"Portraits") not in sys.path:
    sys.path.append(str(GAME/"Tools"/"Portraits"))
if str(HERE) not in sys.path:
    sys.path.insert(0,str(HERE))
import portrait_gltf as pg
from tissue import Canvas,gate,bell
import features
import distinguish
import numpy as np

RELEASED = frozenset(('eudokia','ragna','niketas','thekla','irene','yusuf'))

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def update_shape(attrs,triangles,mm):
    old=attrs['POSITION'].copy()
    new=old+mm*.001
    sel=np.linalg.norm(mm,axis=1)>.0001
    new[~sel]=old[~sel]
    diff=pg.normals(new,triangles,True)-pg.normals(old,triangles,True)
    attrs['POSITION']=new.astype('f')
    normals=attrs['NORMAL'].copy()
    normals[sel]=pg.normalize(normals[sel]+diff[sel])
    attrs['NORMAL']=normals
    return dict(vertices=int(sel.sum()),peak_mm=round(float(np.linalg.norm(mm,axis=1).max()),4))

def sculpt(name,d,f):
    v=d['POSITION']*1000.
    x,y,z=v.T
    a=np.abs(x)
    rig=pg.MODELS[name][1]
    t=y-dict(toxotes=1594.,martim=1633.,kandelaptes=1523.)[rig]
    side=np.tanh(x/14.)
    front=gate((z-dict(toxotes=103.,martim=113.,kandelaptes=119.)[rig])/19.)
    frame=front*gate((73.-a)/11.)*gate((t+103.)/16.)*gate((53.-t)/18.)
    # Protect the complete moving orbital rings and every tear duct contact.
    guard=gate((np.abs(t)-7.)/5.)+gate((11.-a)/5.)
    frame*=np.minimum(guard,1.)
    spot=lambda ax,cy,sx,sy:bell(a-ax,sx)*bell(t-cy,sy)
    mask=lambda cx,cy,sx,sy:bell(x-cx,sx)*bell(t-cy,sy)
    brow=spot(29,16,23,10)
    tip=spot(4,-37,13,9)
    nose=spot(2,-30,11,19)
    malar=spot(41,-22,17,11)
    fold=spot(20,-49,9,20)
    lip=spot(16,-68,18,12)
    corner=spot(25,-70,11,8)
    chin=spot(4,-85,20,15)
    glabella=spot(4,19,11,12)
    zeros=np.zeros_like(x)
    if name=='eudokia':
        dx=.70*tip-.62*lip-.39*chin+.37*side*malar-.31*side*glabella
        dy=-.99*side*brow+.22*malar-.63*side*malar-.85*side*corner+.19*lip-.35*tip+.33*chin
        dz=.64*brow+.57*glabella+.53*tip+.29*nose+.74*malar-.57*side*malar
        dz-=.88*fold+.54*side*lip+.35*corner
        dz+=.48*chin+.72*mask(-12,-65,12,6)-.78*mask(39,-42,16,19)
        # Her reference has a softer, gently narrowing jaw and a lifted Cupid's bow.
        jaw=spot(46,-74,21,21)
        dx-=1.91*side*jaw+.44*side*spot(29,-91,17,16)
        dy+=.76*jaw+.91*spot(5,-65,17,7)+.43*spot(8,-63,5,4)-.42*chin
        dz+=.71*spot(7,-63,11,5)-.51*spot(8,-73,14,5)
    elif name=='ragna':
        # A lifted brow opposes her set jaw. Keep her blunt, slightly uneven bridge.
        dx=.73*tip+.33*nose-.42*lip+.34*chin+.45*side*malar
        dy=.77*side*brow+.34*glabella-.48*side*malar-.78*side*corner-.29*chin
        dz=.56*tip+.48*malar+.34*side*malar+.27*brow-.37*fold
        dz+=.58*spot(9,-64,12,4)-.4*mask(-24,-66,13,6)
    elif name=='niketas':
        # Tense left masseter, one compressed corner of the mouth, raised opposite brow.
        dx=-.41*nose-.52*tip+.37*chin+.49*lip+.78*mask(55,-61,14,16)
        dy=-1.06*side*brow-.34*glabella+.68*side*corner+.4*lip+.39*side*malar
        dz=.44*side*malar+.32*tip+.68*brow-.74*mask(-39,-44,16,20)
        dz+=.55*mask(16,-64,10,7)+.37*chin
    elif name=='irene':
        dx=-.39*tip+.26*chin-.38*lip+.31*side*malar
        dy=.69*side*brow+.68*side*corner+.37*corner+.34*tip-.29*side*malar
        dz=-.53*side*malar-.39*fold+.46*mask(-16,-63,17,9)+.31*tip
    elif name=='thekla':
        dx=.48*tip-.49*lip+.36*chin
        dy=-.55*brow+.72*side*brow-.60*side*corner+.38*side*malar
        dz=.52*glabella+.46*brow-.36*fold-.48*side*lip+.46*tip
    elif name=='yusuf':
        dx=-.51*tip+.39*chin+.27*lip
        dy=-.77*side*brow+.21*tip+.35*side*corner
        dz=.64*glabella+.31*brow+.39*side*malar+.34*tip-.39*fold
    else:
        dx,dy,dz=zeros,zeros,zeros
    mm=(np.column_stack((dx,dy,dz))*frame[:,None]).astype('f')
    assert np.all(mm[(a>11.)&(np.abs(t)<=7.)]==0.)
    if name in distinguish.EYES:
        mm+=distinguish.identity(name,'Skin',d)
    return update_shape(d,f,mm)

def clear_roots(d,f):
    # Several long loose temple locks passed *through* the original brow.
    # Tuck only their concealed centres under the new scarf and under the skin.
    x,y,z=d['POSITION'].T*1000.
    a=abs(x)
    t=y-1594.
    amount=gate((72.-a)/15.)*gate((t+12.)/14.)*gate((65.-t)/14.)*gate((z-89.)/25.)
    mm=np.zeros_like(d['POSITION'])
    mm[:,2]=-18.*amount
    return update_shape(d,f,mm)

def copy_material(source,key,out,tag):
    material=source.material(key)
    for owner in (material,material['pbrMetallicRoughness']):
        for k,old in list(owner.items()):
            if k.endswith('Texture') and isinstance(old,dict):
                i=old['index']
                owner[k]={**old,**out.add_texture(tag+str(i),*source.texture(i))}
    return material

def skin(source,key,out,name):
    m=source.material(key)
    pb=m['pbrMetallicRoughness']
    retrieve=lambda link:source.pixels(link['index'])
    panel=Canvas(name,retrieve(pb['baseColorTexture']),retrieve(pb['metallicRoughnessTexture']),retrieve(m['normalTexture']))
    rgb,orm,normals=features.paint(panel)
    pb['baseColorTexture']=out.texture("complexion",rgb,96)
    pb['metallicRoughnessTexture']=out.texture("roughness",orm,91)
    m['occlusionTexture']=pb['metallicRoughnessTexture']
    m['normalTexture']={**out.texture("relief",normals,96),'scale':.81}
    return m

def atomic(path,data):
    tmp=path.with_suffix(path.suffix+'.tmp')
    tmp.write_bytes(data)
    tmp.replace(path)

def author(name,source,hidden):
    """Take a fresh rig after the iris and headwear pass. Never refine twice."""
    m=source.material(name.title()+'_Skin')['pbrMetallicRoughness']
    assert source.pixels(m['baseColorTexture']['index']).shape[:2]==(2048,2048), 'Use an unpolished base'
    hide=list(hidden)
    proof=dict(character=name,base=sha(source.path),revisions={},source_meshes=len(source.meshes))
    out=pg.Output(name,source)
    print('Authoring',name,flush=True)
    for entry in source.g['meshes']:
        key=entry['name']
        body=key.split('_',1)[1]
        d,f=source.surface(key)
        if body=='Skin':
            proof['revisions'][body]=sculpt(name,d,f)
            m=skin(source,key,out,name)
        else:
            if body in ('Hair','Strands') and name in ('ragna','irene'):
                mm=distinguish.feather(name,body,d,f,source)
                proof['revisions'][body]=update_shape(d,f,mm)
            elif body=='Beard' and name=='yusuf':
                proof['revisions'][body]=distinguish.whisker_value(d,f)
                f,count=distinguish.whisker_guards(d,f,source)
                proof['revisions'][body]['fine_guards']=count
            elif body=='Gold' and name=='irene':
                mm=distinguish.circlet(d,f)
                proof['revisions'][body]=update_shape(d,f,mm)
            elif body=='Strands' and name=='niketas':
                mm=distinguish.tuck_ear(d,f)
                proof['revisions'][body]=update_shape(d,f,mm)
            elif name in distinguish.EYES and body in distinguish.OCCULAR:
                mm=distinguish.identity(name,body,d)
                proof['revisions'][body]=update_shape(d,f,mm)
            m=copy_material(source,key,out,'source_')
        out.append(body,d,f,m)
        if 'extras' in entry:
            out.g['meshes'][-1]['extras']=deepcopy(entry['extras'])
    if name=='eudokia':
        donor=pg.Model.source(name)
        assert np.allclose(source.bind,donor.bind) and source.joints==donor.joints
        d,f=donor.surface('Hair')
        proof['revisions']['Hair']=clear_roots(d,f)
        out.append('Hair',d,f,copy_material(donor,'Hair',out,'original_'))
        # The original Groom starts with nine incomplete brow cards. Some
        # cross the skin by 2–3 mm. The 140 true eyelash quads follow them.
        d,f=donor.surface('Groom')
        overhang=f.max(axis=1)<32
        assert int(overhang.sum())==14
        keep,remap=np.unique(f[~overhang],return_inverse=True)
        f=remap.reshape((-1,3))
        assert np.array_equal(keep,np.arange(32,592))
        assert np.all(f.reshape((-1,6))//4==np.arange(140)[:,None])
        d={k:arr[keep] for k,arr in d.items()}
        out.append('Lashes',d,f,copy_material(donor,'Groom',out,'original_'))
        proof['revisions']['Lashes']={'discarded_cards':9,'triangles':len(f)}
        hide+=['Hair','Detail','Groom']
        proof['donor']=sha(donor.path)
    return out,hide,proof

def build(name):
    role,rig=pg.MODELS[name]
    source=pg.Model(pg.HERE/'out'/role/'face.glb')
    cfg=source.path.with_suffix('.json')
    manifest=json.loads(cfg.read_bytes())
    out,hide,proof=author(name,source,manifest['hide'])
    manifest['hide']=hide
    proof['manifest']=sha(cfg)
    directory=HERE/'out'/role
    directory.mkdir(exist_ok=True,parents=True)
    file=directory/'face.glb'
    block=out.packet()
    temp=file.with_suffix('.check')
    temp.write_bytes(block)
    changed=pg.Model(temp)
    assert changed.joints==source.joints and np.array_equal(changed.bind,source.bind)
    for key in source.meshes:
        a,f=source.surface(key)
        b,g=changed.surface(key)
        extra=key=="Yusuf_Beard"
        assert np.array_equal(f,g[:len(f)] if extra else g)
        if extra:
            assert g[len(f):].min()>=len(a['POSITION'])
        for data in ('JOINTS_0','WEIGHTS_0','TEXCOORD_0'):
            assert np.array_equal(a[data],b[data][:len(a[data])] if extra else b[data]),(key,data)
    assert proof['base']==sha(source.path) and proof['manifest']==sha(cfg)
    proof['output']=sha(temp)
    proof['modified_materials']=len(changed.meshes)
    proof['maps']={'albedo':[4096,4096],'normal':[2048,2048],'orm':[2048,2048]}
    temp.replace(file)
    atomic(file.with_suffix('.json'),(json.dumps(manifest,indent=2)+'\n').replace('\n',os.linesep).encode())
    atomic(directory/'stats.json',(json.dumps(out.stats,indent=2)+'\n').replace('\n',os.linesep).encode())
    atomic(directory/'evidence.json',(json.dumps(proof,indent=2)+'\n').encode())
    print(name,proof['output'][:10],round(len(block)/1048576,2),'MiB',proof['revisions'],flush=True)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    if HERE.parent==GAME/'Tools'/'Portraits':
        parser.error('Use Tools/Portraits/make.py to rebuild from fresh decoded rigs.')
    parser.add_argument('heroes',nargs='+',choices=list(pg.MODELS))
    for hero in parser.parse_args().heroes:
        build(hero)
