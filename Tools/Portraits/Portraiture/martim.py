"""Martim Anes. Original Body04 4K pigment and alpha groom on the decoded rig.

Run after Tools/Actors/decode.mjs. The live generator defaults to work/martim.
Use --publish to install the two skinned materials in Tools/Portraits/out/martim.
Native eye and cornea materials stay on the original actor in both cases.
"""
from pathlib import Path
import argparse
import hashlib
import io
import json
import sys
import numpy as np
from PIL import Image
import cv2

sys.dont_write_bytecode=True
HERE=Path(__file__).resolve().parent
GAME=next(p for p in HERE.parents if (p/'Tools/Portraits/portrait_gltf.py').exists())
PROD=GAME/'Tools'/'Portraits'
sys.path.append(str(GAME/'Tools/Portraits'))
from portrait_gltf import Model,Output,DECODED,ORIGINAL
from portraits import copy_material,atomic,update_shape
from tissue import gate,bell,gauss,plus
from distinguish import whisker_guards

PLATE=ORIGINAL/'source/martim/Body04/Textures/Face.png'
def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def pigment(out,key,image):
    """Keep the original pore grain and signed normal perturbations lossless."""
    stream=io.BytesIO()
    Image.fromarray(image.clip(0,255).astype('u1')).save(stream,'PNG',compress_level=4)
    return out.add_texture(key,stream.getvalue(),'image/png')

def skin(out,source,d,f,m,proof):
    """Rework the original UV chart. The old scar stays where the mesh has it."""
    v=d['POSITION']*1000.
    x,y,z=v.T
    y=y-1633.
    a=np.abs(x)
    inner=gate((np.abs(y)-9.)/4.5)
    front=inner*gate((z-113.)/23.)*gate((69.-a)/12.)*gate((y+60.)/18.)*gate((43.-y)/14.)
    bridge=bell(x+1.,8.)*bell(y+30.,16.)
    arch=bell(a-17.,13.)*bell(y-17.,8.)
    cheek=bell(a-43.,15.)*bell(y+23.,12.)
    upper=bell(x+4.,8.)*bell(y-24.,12.)
    side=np.tanh(x/12.)
    mm=np.stack([.34*side*cheek-.29*upper-.19*bridge,
                 -.47*arch+.24*side*arch-.36*bridge+.4*cheek,
                 .59*arch+.28*upper+.57*cheek+.39*bridge],axis=1)*front[:,None]
    proof['shape']=update_shape(d,f,mm)
    proof['preserved_lid_vertices']=int((inner==0).sum())
    assert np.array_equal(v[inner==0],d['POSITION'][inner==0]*1000.)
    # Subtle sun-cured undertone across the whole chart avoids a seam at the ears.
    old=np.asarray(Image.open(PLATE).convert('RGB'))
    assert old.shape==(4096,4096,3)
    curve=np.arange(256,dtype='f')[:,None]*[.966,.934,.903]
    target=cv2.LUT(old,np.round(curve).clip(0,255).astype('u1')[None,:,:])
    u0,u1,v0,v1=638,1388,258,1090
    wide=np.s_[v0*2:v1*2,u0*2:u1*2]
    half=np.s_[v0:v1,u0:u1]
    region=target[wide].astype('f')
    h,w=region.shape[:2]
    x=(1013.-u0-(np.arange(w,dtype='f')+.5)*.5)[None,:]
    y=(v0+(np.arange(h,dtype='f')+.5)*.5)[:,None]
    a=np.abs(x)
    frame=gate((358.-a)/48.)*gate((y-269.)/55.)*gate((1080.-y)/160.)
    def stamp(u,v,dx,dy):
        return bell(x-u,dx)*bell(y-v,dy)*frame
    def twin(u,v,dx,dy):
        return bell(a-u,dx)*bell(y-v,dy)*frame
    rng=np.random.default_rng(843153)
    def grain(sx,sy):
        field=gauss(rng.standard_normal((h,w),dtype='f'),sx,sy)
        return field/max(field.std(),.001)
    pore=grain(.74,.56)
    flush=grain(16.,13.)
    sun=grain(5.6,3.4)
    # The original cheek grain is stronger than the forehead and nose grain.
    # Keep its low spatial frequencies and subdue just the sharp leathery relief.
    sideburn=twin(227.,505.,93.,76.)+twin(269.,601.,78.,60.)*.57
    temple=twin(235.,649.,114.,92.)
    muzzle=twin(86.,427.,93.,58.)
    crown=stamp(7.,858.,245.,148.)
    malar=twin(137.,559.,92.,61.)
    lip=stamp(1.,392.,48.,12.)
    nose=stamp(-3.,534.,39.,66.)
    crease=twin(115.,579.,74.,15.)
    # Trace an interrupted, healed seam, using the actual pale pixels to select
    # the edge. This follows the donor's left-side injury in all wardrobe views.
    track=np.interp(y,[506,512,523,536,557,589,604,620,644,668,690,710,726,756],
                       [-98,-126,-145,-165,-184,-207,-209,-210,-207,-203,-224,-245,-253,-282]).astype('f')
    scar=bell(x-track,8.)*gate((y-506.)/18.)*gate((757.-y)/35.)
    delta=region[:,:,2]-gauss(region[:,:,2],13.)
    seam=scar*gate((delta+2.)/21.)
    edge=scar*(1.-gate((delta+5.)/16.))
    # Soft broken colour, directed heat through the cheeks, nose and lower lip.
    region+=(gauss(region,1.28)-region)*(.22*sideburn+.07*crown)[...,None]
    plus(region,frame*(.33*pore+.32*sun+.42*flush),(2.2,1.45,.95))
    plus(region,temple*(1.-seam),(-2.9,-2.5,-1.8))
    plus(region,crown,(-3.8,-3.4,-3.5))
    plus(region,(.82+.12*flush)*malar,(2.8,-1.5,-.6))
    plus(region,nose,(2.6,-1.4,-1.2))
    plus(region,crease,(-1.4,-3.,-2.))
    plus(region,lip,(4.9,-.7,1.5))
    plus(region,seam*(.76+.18*sun),(2.,-1.,.8))
    plus(region,edge,(-2.6,-5.,-3.))
    plus(region,muzzle,(1.,.5,.5))
    # A soft concavity either side of the original glabellar fold, no etched line.
    plus(region,stamp(-13.,689.,9.,23.)+stamp(10.,696.,7.,29.),(-4.1,-3.6,-2.9))
    target[wide]=np.rint(region).clip(0.,255.).astype('u1')
    def down(t):
        return cv2.resize(t,(u1-u0,v1-v0),interpolation=cv2.INTER_AREA)
    orm=source.pixels(1)[:,:,:3].copy()
    rough=orm[half][:,:,1].astype('f')
    rough+=down(7.*sideburn+5.8*muzzle-8.2*crown-15.*nose-16.*lip-7.*seam
                +frame*(1.7*sun+.8*flush+.55*pore))
    orm[half][:,:,1]=np.rint(rough).clip(68,216).astype('u1')
    normal=source.pixels(2).copy()
    n=normal[half].astype('f')/127.5-1.
    edges=n-gauss(n,.95)
    n-=edges*down(.39*sideburn+.11*temple+.10*malar+.12*crown)[...,None]
    dy,dx=np.gradient(down(pore*frame))
    n[:,:,0]-=.015*dx
    n[:,:,1]+=.015*dy
    n/=np.maximum(.001,np.linalg.norm(n,axis=2,keepdims=True))
    normal[half]=np.rint((n+1.)*127.5).clip(0.,255.).astype('u1')
    pb=m['pbrMetallicRoughness']
    pb['baseColorTexture']=pigment(out,'body04_sun',target)
    m['occlusionTexture']=pb['metallicRoughnessTexture']=pigment(out,'body04_orm',orm)
    m['normalTexture']=pigment(out,'body04_relief',normal)

def sideburns(source,d,f,proof):
    """Root fine transitional hair on the actual cheek surface on each side.

    Sampling by triangle area gives the same follicle density across the broad
    cheekbone and the tighter mesh just in front of the ear. Short, isolated
    fibres die away into warm stubble before reaching the pale scar.
    """
    skin,tri=source.surface('Skin')
    rng=np.random.default_rng(226871)
    cells=skin['POSITION'][tri]*1000.
    normals=skin['NORMAL'][tri]
    def field(point,n):
        x,y,z=point.T
        y=y-1633.
        a=abs(x)
        side=gate((a-48.)/13.)*gate((87.-a)/4.)*gate((z-84.)/10.)*gate((160.-z)/13.)
        side*=gate((-.05-y)/13.)*gate((y+78.)/18.)*gate((np.sign(x)*n[:,0]-.38)/.42)
        edge=bell(y+28.+.76*(z-104.),10.)*gate((z-94.)/8.)
        lock=bell(z-99.,8.)*bell(y+26.,22.)
        return side*(.85*edge+.78*lock)
    def unit(vec):
        return vec/np.maximum(np.linalg.norm(vec,axis=-1,keepdims=True),1e-7)
    weight=field(cells.mean(axis=1),normals.mean(axis=1))
    weight*=np.linalg.norm(np.cross(cells[:,1]-cells[:,0],cells[:,2]-cells[:,0]),axis=1)
    weight=weight.astype('d')
    ids=rng.choice(len(tri),610,replace=True,p=weight/weight.sum())
    frac=rng.dirichlet([1.,1.,1.],len(ids))[:,:,None]
    root=(cells[ids]*frac).sum(axis=1)
    n=unit((normals[ids]*frac).sum(axis=1))
    keep=field(root,n)>.052
    root,n=root[keep],n[keep]
    count=len(root)
    x,y,z=root.T
    steps=4
    tip=np.stack([-np.sign(x)*.21,-np.ones(count),rng.uniform(-.21,.91,count)],axis=1)
    tip=unit(tip-n*(tip*n).sum(axis=1,keepdims=True))
    perp=unit(np.cross(tip,n))
    t=np.linspace(0.,1.,steps)[None,:,None]
    size=rng.uniform(1.3,4.9,(count,1,1))*(.68+.32*gate((1614.-y)/22.))[:,None,None]
    length=size*t
    lift=.025+(.15+.06*size)*np.sin(t*1.87)
    bend=rng.uniform(-.17,.17,(count,1,1))*length*t
    spine=root[:,None]+tip[:,None]*length+n[:,None]*lift+perp[:,None]*bend
    width=rng.uniform(.068,.151,(count,1,1))*(1.-.81*t**1.2)
    cards=np.stack((spine-perp[:,None]*width,spine+perp[:,None]*width),axis=2)
    # An opaque sliver of the existing alpha atlas. The shape
    # of each tapered hair comes from geometry, with no transparent dead edge.
    channels=source.pixels(21)
    assert channels[282:287,878:881,3].min()>209
    uv=np.zeros((count,steps,2,2))
    uv[:,:,:,0]=[878.8,880.1]
    uv[:,:,:,1]=282.5+t*3.85
    color=np.zeros((count,steps,2,4),dtype='f')
    bright=rng.random(count)<.075
    tone=np.where(bright,rng.uniform(.27,.51,count),rng.uniform(.072,.19,count))
    color[:,:,:,:3]=tone[:,None,None,None]*(.76+.24*t[:,:,:,None])*[1.,.78,.61]
    color[:,:,:,3]=1.
    total=count*steps*2
    attrs=dict(POSITION=cards.reshape(total,3)*.001,
               NORMAL=np.repeat(n,steps*2,axis=0),TEXCOORD_0=uv.reshape(total,2)/1024.,
               COLOR_0=color.reshape(total,4),
               JOINTS_0=np.tile([source.joints.index('head'),0,0,0],(total,1)),
               WEIGHTS_0=np.tile([1.,0.,0.,0.],(total,1)))
    offset=len(d['POSITION'])
    for k in d:
        d[k]=np.concatenate((d[k],attrs[k].astype(d[k].dtype)))
    first=offset+np.arange(0,total,2).reshape(count,steps)[:,:-1].ravel()
    addition=(first[:,None]+[0,1,2,2,1,3]).reshape(-1,3)
    proof['barber']['tapered_sideburns']=int(count)
    return np.vstack((f,addition))

def groom(source,d,f,proof):
    """Taper the old broad cards. Grow individual whiskers from their follicles."""
    steps=2005*6
    old=len(d['POSITION'])
    assert f[:8020].max()<steps and f[8020:].min()==steps and old==15830
    rng=np.random.default_rng(77457)
    points=d['POSITION']*1000.
    rgb=d['COLOR_0']
    original=points.copy()
    # Beard ribbons on the donor have a broad blunt end. Retain root and
    # middle samples and feather the tip, strongest on the upper lip.
    hair=points[:steps].reshape(-1,3,2,3)
    center=hair.mean(axis=2,keepdims=True)
    x,y,z=center.mean(axis=(1,2)).T
    y=y-1633.
    near=(np.abs(x)<33.)&(z>158.)&(y>-78.)
    cheek=(np.abs(x)>36.)&(y>-78.)
    trim=(z<104.)&(y>-57.)
    base=rng.uniform(.82,1.03,len(hair))
    scale=np.stack([np.minimum(1.,base+.07),.93*base,.63*base],axis=1)
    scale[near,2]*=.83
    scale[trim]*=.32
    scale[(~trim)&cheek]*=.83
    hair[:]=center+(hair-center)*scale[:,:,None,None]
    hair[trim]=center[trim,:1]+(hair[trim]-center[trim,:1])*.64
    colours=rgb[:steps].reshape(-1,3,2,4)
    level=colours[:,0,0,0]
    dark=level<.31
    # Grey is scattered in complete strands. Pull brightest arcs on the
    # goatee down and carry a few warm ones back through the side locks.
    silver=(rng.random(len(hair))<.105+.07*cheek-.065*near)&dark
    pepper=dark&~silver
    colours[~dark,:,:,:3]*=np.array([.83,.8,.77])*(.75+.25*rng.random((int((~dark).sum()),1,1,1)))
    colours[pepper,:,:,:3]*=np.array([1.16,1.22,1.27])
    colours[silver,:,:,:3]=rng.uniform(.18,.49,(int(silver.sum()),1,1,1))*[1.,.88,.73]
    colours[trim,:,:,:3]=rng.uniform(.11,.31,(int(trim.sum()),1,1,1))*[1.,.82,.68]
    colours[:,:,:,:3]*=np.array([.73,.96,1.])[:,None,None]
    # Second group is a mixture of brows, eyelash cards and shaved temples.
    # Preserve complete eyelash quads, including original positions and colour.
    cards=points[steps:].reshape(-1,2,2,3)
    centre=cards.mean(axis=2,keepdims=True)
    x,y,z=centre.mean(axis=(1,2)).T
    y=y-1633.
    brow=(z>123.)&(y>10.)
    scalp=z<123.
    covers=rgb[steps:].reshape(-1,2,2,4)
    scale=np.ones((len(cards),2))
    scale[brow]=[.91,.69]
    scale[scalp]=[.49,.34]
    ids=scalp|brow
    cards[ids]=centre[ids]+(cards[ids]-centre[ids])*scale[ids,:,None,None]
    cards[scalp]=centre[scalp,:1]+(cards[scalp]-centre[scalp,:1])*.72
    covers[scalp,:,:,:3]=rng.uniform(.14,.36,(int(scalp.sum()),1,1,1))*[1.,.76,.61]
    covers[brow,:,:,:3]*=rng.uniform(.9,1.22,(int(brow.sum()),1,1,1))*[1.,.98,.91]
    assert np.array_equal(cards[~ids],original[steps:].reshape(-1,2,2,3)[~ids])
    proof['barber']=update_shape(d,f,points-original)
    proof['barber']['untouched_lash_quads']=int((~ids).sum())
    proof['barber']['tapered_brows']=int(brow.sum())
    proof['barber']['temple_stubble']=int(scalp.sum())
    # Reuse six-step curvature and wind breaks from the alchemist, with a much
    # darker distribution and shorter tipped hairs following Martim's jaw.
    dg={k:v[:steps].copy() for k,v in d.items()}
    extra,count=whisker_guards(dg,f[:8020],source)
    fibres=dg['COLOR_0'][steps:].reshape(-1,6,2,4)
    pale=fibres[:,-1,0,0]>.39
    fibres[pale,:,:,:3]*=rng.uniform(.51,.83,(int(pale.sum()),1,1,1))*[1.,.91,.82]
    fibres[~pale,:,:,:3]*=[1.07,.9,.79]
    for k in d:
        d[k]=np.concatenate((d[k],dg[k][steps:]))
    proof['barber']['new_individual_whiskers']=int(count)
    return sideburns(source,d,np.vstack([f,extra[8020:]+old-steps]),proof)

def build(reference=False,publish=False):
    source=Model(DECODED/'martim'/'martim.glb')
    out=Output('martim',source)
    proof={'rig':sha(source.path),'pigment':sha(PLATE),'reference':reference}
    for key in ('Skin','Groom'):
        d,f=source.surface(key)
        if key=='Skin':
            m=source.material(key)
            pb=m['pbrMetallicRoughness']
            if reference:
                pb['baseColorTexture']=out.add_texture('body04',PLATE.read_bytes(),'image/png')
                for o,slot in ((m,'normalTexture'),(m,'occlusionTexture'),(pb,'metallicRoughnessTexture')):
                    ref=o[slot]['index']
                    o[slot]=out.add_texture('old_'+str(ref),*source.texture(ref))
            else:
                skin(out,source,d,f,m,proof)
        else:
            m=copy_material(source,key,out,'stock_')
            if not reference:
                f=groom(source,d,f,proof)
        out.append(key,d,f,m)
        # The native skin and barber logic deliberately match these exact names.
        for collection in ('materials','meshes','nodes'):
            out.g[collection][-1]['name']=key
    if HERE.parent==PROD:
        directory=PROD/('out' if publish else 'work')/('martim_reference' if reference else 'martim')
    else:
        if publish: raise ValueError('Publish from Tools/Portraits/Portraiture only')
        directory=HERE/('reference' if reference else 'out')/'martim'
    directory.mkdir(parents=True,exist_ok=True)
    file=directory/'face.glb'
    block=out.packet()
    check=file.with_suffix('.glb.check')
    with check.open('xb') as stream:
        stream.write(block)
    final=Model(check)
    assert final.joints==source.joints and np.array_equal(final.bind,source.bind)
    assert set(final.meshes)=={'Skin','Groom'}
    for key in ('Skin','Groom'):
        a,f=source.surface(key)
        b,g=final.surface(key)
        assert np.array_equal(f,g[:len(f)])
        for attr in ['JOINTS_0','WEIGHTS_0','TEXCOORD_0']:
            assert np.array_equal(a[attr],b[attr][:len(a[attr])])
        assert final.material(key)['name']==key
        assert np.isfinite(b['POSITION']).all()
        assert np.allclose(np.linalg.norm(b['NORMAL'],axis=1),1.,atol=.001)
        tri=b['POSITION'][g]*1000.
        flat=np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0])
        assert np.linalg.norm(flat,axis=1).min()>.005
        if key=='Groom':
            head=source.joints.index('head')
            assert set(b['JOINTS_0'][b['WEIGHTS_0']>.001])=={head}
            assert (flat*b['NORMAL'][g].mean(axis=1)).sum(axis=1).min()>0.
        else:
            y=a['POSITION'][:,1]*1000.-1633.
            lid=abs(y)<=9.
            for attr in ['POSITION','NORMAL']:
                assert np.array_equal(a[attr][lid],b[attr][lid])
    proof.update(output=sha(check),meshes=out.stats)
    check.replace(file)
    atomic(file.with_suffix('.json'),(json.dumps(dict(hide=['Skin','Groom'],tints={}),indent=2)+'\n').encode())
    if not publish:
        atomic(directory/'evidence.json',(json.dumps(proof,indent=2)+'\n').encode())
    atomic(directory/'stats.json',(json.dumps(out.stats,indent=2)+'\n').encode())
    print(proof,flush=True)

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    if not __debug__:
        ap.error('Build validation requires Python assertions.')
    mode=ap.add_mutually_exclusive_group()
    mode.add_argument('--reference',action='store_true')
    mode.add_argument('--publish',action='store_true')
    args=ap.parse_args()
    build(args.reference,args.publish)
