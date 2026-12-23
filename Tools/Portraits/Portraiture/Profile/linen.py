"""Thekla's aged neck chart and a turned hem on the original three linen bands."""
import numpy as np
import cv2
from .fields import islands,unit
from tissue import gate,gauss,plus,bell

def complexion(source,out,d,f,material,proof):
    """Carry subtle pigmentation and pores down the independent throat island."""
    p=material['pbrMetallicRoughness']
    rgb=source.pixels(p['baseColorTexture']['index']).copy()
    orm=source.pixels(p['metallicRoughnessTexture']['index']).copy()
    norm=source.pixels(material['normalTexture']['index']).copy()
    assert rgb.shape==(4096,4096,3) and orm.shape==norm.shape==(2048,2048,3)
    rng=np.random.default_rng(12786)
    # UV U follows neck height and V runs along its circumference. Across
    # the throat, V = 1667 sits directly under the tip of the chin.
    hi=np.s_[2612:4052,136:896]
    lo=np.s_[1306:2026,68:448]
    region=rgb[hi].astype('f')
    h,w=region.shape[:2]
    u=(68.+(np.arange(w,dtype='f')+.5)/2.)[None,:]
    v=(-361.+(np.arange(h,dtype='f')+.5)/2.)[:,None]
    def field(sx,sy):
        n=gauss(rng.standard_normal((h,w),dtype='f'),sx,sy)
        return n/np.maximum(.001,n.std())
    sun=field(12.,22.)
    heat=field(4.2,7.3)
    pore=field(.74,1.05)
    grain=field(1.5,2.5)
    frame=gate((u-72.)/24.)*gate((440.-u)/36.)*gate((348.-np.abs(v))/58.)
    neck=frame*(.64+.36*bell(v,172.))
    # The crease catches light along each side of the windpipe. Interrupt
    # its centre and ends. Avoid an even dark ring across the neck.
    folds=np.zeros((h,w),dtype='f')
    aperture=np.zeros((h,w),dtype='f')
    for idx,sourceU in enumerate([226.,272.,302.]):
        line=sourceU+.0017*v*v+2.1*np.sin(.06*v+idx)+1.6*heat
        weight=bell(v+28.-18.*idx,112.)*(.52+.38*gate((sun+1.)/2.2))
        folds+=bell(u-line,1.85+idx*.38)*weight
        aperture+=bell(u-line-3.,2.)*weight
    spots=np.zeros_like(folds,dtype='u1')
    for _ in range(450):
        x,y=int(rng.uniform(80,w-80)),int(rng.uniform(40,h-40))
        diameter=rng.uniform(.52,3.4)
        cv2.ellipse(spots,(x,y),(round(diameter),round(diameter*1.36)),float(rng.uniform(-30.,30.)),0,
                       360,int(rng.uniform(28,155)),thickness=-1,lineType=cv2.LINE_AA)
    freckles=gauss(spots.astype('f')*(1./255.),1.42)
    plus(region,neck,(-2.8,-4.5,-3.1))
    plus(region,neck*(.51*sun+.55*heat+.64*pore+.62*grain),(5.4,4.6,3.97))
    plus(region,neck*(.48*sun+.35*heat),(2.1,-.32,-.6))
    plus(region,neck*freckles,(-30.,-34.,-24.))
    plus(region,neck*folds,(-8.,-8.3,-5.7))
    plus(region,neck*aperture,(4.3,3.5,3.1))
    rgb[hi]=np.rint(region).clip(0,255).astype('u1')
    def half(a):return cv2.resize(a,(w//2,h//2),interpolation=cv2.INTER_AREA)
    normal=norm[lo].astype('f')/127.5-1.
    bump=half(neck*(.13*pore+.09*grain-.12*folds+.055*aperture))
    dy,dx=np.gradient(bump)
    normal[:,:,0]-=dx
    normal[:,:,1]+=dy
    norm[lo]=np.rint((unit(normal)+1.)*127.5).clip(0,255).astype('u1')
    rough=orm[lo][:,:,1].astype('f')
    rough+=half(neck*(1.5+sun*2.+pore*1.4+heat*1.6+folds*6.))
    orm[lo][:,:,1]=np.rint(rough).clip(40,235).astype('u1')
    p['baseColorTexture']=out.texture('throat',rgb,97)
    p['metallicRoughnessTexture']=out.texture('throat_orm',orm,94)
    material['occlusionTexture']=p['metallicRoughnessTexture']
    material['normalTexture']={**out.texture('throat_relief',norm,96),'scale':.81}
    proof['neck']={'u':[68,448],'v':[1306,2026],'unchanged_mesh':True}

def headcloth(donor,base,d,f,m,proof):
    from .crown import close
    pos=d['POSITION']*1000.
    n=d['NORMAL']
    # UV chart seams are already sewn. Work only on real open hems of
    # the three overlaid head bands and leave the hanging tail intact.
    patches={k:[v] for k,v in d.items()}
    indices=[f]
    offset=len(pos)
    count=0
    for group in islands(pos,f):
        if len(group) not in (426,418,411):continue
        t=f[np.isin(f[:,0],group)]
        _,mapping=np.unique(pos[group].round(2),axis=0,return_inverse=True)
        mp=np.arange(len(pos))
        mp[group]=mapping
        ordered=np.concatenate([t[:,[0,1]],t[:,[1,2]],t[:,[2,0]]])
        _,i,c=np.unique(np.sort(mp[ordered],axis=1),axis=0,return_index=True,return_counts=True)
        edges=ordered[i[c==1]]
        count+=len(edges)
        tangent=unit(pos[edges[:,1]]-pos[edges[:,0]])
        normal=unit(n[edges].mean(axis=1))
        out=unit(np.cross(tangent,normal))
        directions=np.zeros_like(pos)
        for col in [0,1]:np.add.at(directions,mp[edges[:,col]],out)
        ids=np.unique(edges)
        direction=unit(directions[mp[ids]])
        surface=n[ids]
        # Project the fold perpendicular to the averaged surface normal.
        direction=unit(direction-surface*(surface*direction).sum(axis=1,keepdims=True))
        uv=d['TEXCOORD_0'][ids]
        old=edges
        edge_remap=np.full(len(pos),-1,dtype=int)
        edge_remap[ids]=np.arange(len(ids))
        edge_ix=edge_remap[edges]
        for outward,depth,angle,tone in [(1.23,.45,.6,.98),(1.86,1.83,1.26,.89),
                                         (1.34,3.42,1.85,.74),(.22,5.76,2.19,.60)]:
            ring=pos[ids]+direction*outward-surface*depth
            normal=unit(surface*np.cos(angle)+direction*np.sin(angle))
            new={k:v[ids].copy() for k,v in d.items()}
            new['POSITION']=ring*.001
            new['NORMAL']=normal
            new['TEXCOORD_0']=uv+np.column_stack((np.zeros(len(ids)),np.full(len(ids),depth*.003)))
            new['COLOR_0'][:,:3]*=tone
            for key in new:patches[key].append(new[key].astype(d[key].dtype))
            upper=edge_ix+offset
            indices.append(np.c_[old[:,0],upper[:,0],old[:,1],old[:,1],upper[:,0],upper[:,1]].reshape(-1,3))
            offset+=len(ids)
            old=upper
    assert count==399
    for key in d:d[key]=np.concatenate(patches[key])
    result=np.vstack(indices)
    proof['linen']={'turned_edges':count,'new_triangles':len(result)-len(f)}
    sewn=close(d,result)
    proof['linen']['crown_triangles']=len(sewn)-len(result)
    return sewn
