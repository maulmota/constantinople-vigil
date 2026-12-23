"""Original ceramic and cloisonné finishes for the clock mask.

Every map is periodic and expressed in glTF tangent conventions. The casting
and enamel colours are only material tints. The tiles carry wear and mineral
variation but no camera-space shading.
"""
import numpy as np
from scipy.ndimage import map_coordinates
from scipy.spatial import cKDTree

def tiles(surface,n=448):
    rng=np.random.default_rng(21082 if surface=='porcelain' else 21083)
    row,col=np.indices((n,n),dtype=np.float32)/n
    def velvet(k):
        a=rng.normal(0,1,(k,k)).astype('f4')
        return map_coordinates(a,[row*k,col*k],order=3,mode='grid-wrap')
    a,b,c,d,e=[velvet(q) for q in (4,11,27,75,141)]
    grit=rng.normal(0.,1.,row.shape).astype('f4')
    def clip(x):return np.clip(x,0.,1.)
    fleck=clip(.9*e+.55*grit-1.85)
    if surface=='porcelain':
        # Fine irregular crazing in the glaze. Only short runs carry an ochre
        # deposit, leaving most of the face as a clean milky reflector.
        sites=rng.random((47,2))
        coords=np.stack(((col+.024*a+.006*b+.0015*c+.0005*d)%1,
                         (row+.027*b+.007*a+.0014*d+.0005*e)%1),axis=-1)
        pair=cKDTree(sites,boxsize=1.).query(coords.reshape(-1,2)%1.,k=2)[0]
        width=(pair[:,1]-pair[:,0]).reshape(n,n)
        craquelure=np.exp(-width*321)*clip(.13+.57*b+.31*c+.15*d)
        grain=.949+.017*a+.012*b+.008*c+.005*d+.003*e+.004*grit
        stain=clip(.36+.24*a-.15*b+.12*c)
        colour=grain[...,None]*[1.,1.,1.]+stain[...,None]*[.026,-.015,-.091]
        colour-=craquelure[...,None]*[.178,.256,.296]+fleck[...,None]*[.063,.103,.147]
        rough=.755+.05*b+.071*e+.042*grit+.176*craquelure+.091*fleck
        relief=.090*b+.033*c+.011*d+.012*grit-.29*craquelure-.086*fleck
        occ=.99-.234*craquelure-.138*fleck
    else:
        # Conchoidal blue mottling and pinholes in the enamel wells.
        river=np.sin(2*np.pi*(row*7+col*3+.51*a+.31*b+.063*c+.021*d))
        jewel=clip(.37+.24*a+.18*b+.12*c+.10*d)
        stone=clip(.17+.21*c+.085*b-.12*river)
        colour=(.83+.068*b+.031*d+.016*grit)[...,None]*[.87,.91,.988]
        colour+=jewel[...,None]*[-.083,.14,.118]+stone[...,None]*[.091,.139,.092]
        colour+=fleck[...,None]*[.17,.073,-.028]
        rough=.642+.085*d+.062*c+.09*grit+.34*fleck
        relief=.105*b+.077*c+.025*river+.031*d+.024*e+.008*grit-.194*fleck
        occ=.973-.191*fleck
    dx=np.roll(relief,-1,axis=1)-np.roll(relief,1,axis=1)
    dy=np.roll(relief,-1,axis=0)-np.roll(relief,1,axis=0)
    normal=np.stack((-dx,dy,np.ones_like(dx)),axis=-1)
    normal=.5+.5*normal/np.linalg.norm(normal,axis=2,keepdims=True)
    orm=np.stack((occ,rough,np.full_like(occ,.98)),axis=-1)
    return tuple(np.uint8(np.rint(255*clip(im))) for im in (colour,orm,normal))

def bind(r,quick):
    for name,tint,metal,roughness,strength in (
        ('porcelain','F4E4CA',.034,.54,.37),
        ('cloisonne','244E9B',.29,.405,.41)):
        label='face_'+name
        if not quick:r.textures[label]=tiles(name)
        r.material(label,tint,metal,roughness,None if quick else label)
        if not quick:r.materials[label]['normalTexture']['scale']=strength
