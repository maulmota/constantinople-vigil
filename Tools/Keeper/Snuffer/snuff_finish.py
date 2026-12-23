"""Black oil, beaten latten and lint on the Keeper's lamp tool."""
import numpy as np
from scipy.ndimage import map_coordinates

def _clamp(v):
    return np.clip(v,0.,1.)

def skin(n=640):
    """Original repeatable abrasion, cross grain, deposits and raised edges."""
    rng=np.random.default_rng(94812)
    v,u=np.indices((n,n),dtype='f4')/n
    def grain(row,col):
        m=rng.standard_normal((row,col),dtype='f4')
        return map_coordinates(m,[v*row,u*col],mode='grid-wrap',order=3)
    a,b,c,d,e=(grain(k,k) for k in (6,19,35,78,194))
    fine=rng.standard_normal(u.shape,dtype='f4')
    # Drawn tool-marks run around the shaft. The sharper runs only show
    # where oil and hand wear have stripped the gunmetal surface.
    thread=grain(359,12)
    hammer=grain(61,37)
    scratch=grain(322,24)
    dry=np.maximum(.0,np.minimum(1.,.42+.19*a+.18*c-.18*d))
    fissure=np.exp(-np.abs(scratch+.022*e+.081*thread)*21.)*dry
    soot=_clamp(.3+.23*a+.17*b+.19*c+.12*d-.525)
    pits=_clamp((.54*c+.65*e+.43*fine-1.45)*1.7)
    pore=_clamp(.46*d+.50*fine+.67*e-1.5)
    veil=.92+.039*a+.046*b+.031*c+.033*d+.03*e+.016*thread+.021*fine
    rgb=veil[...,None]*[1.,1.,1.]+soot[...,None]*[-.37,-.23,-.20]
    rgb+=dry[...,None]*[.012,.026,.023]
    rgb-=pits[...,None]*[.27,.22,.19]+fissure[...,None]*[.15,.12,.10]
    height=.16*b+.14*c+.116*hammer+.054*thread+.031*e+.022*fine-.43*pits-.25*fissure+.051*pore
    dx,dy=(np.roll(height,-1,axis=k)-np.roll(height,1,axis=k) for k in (1,0))
    normal=np.stack((-dx,dy,np.ones_like(dx)),-1)
    normal=.5+.5*normal/np.linalg.norm(normal,axis=2,keepdims=True)
    ao=.985-.28*pits-.19*soot-.06*fissure
    rough=.465+.047*b+.033*hammer+.044*c+.032*thread+.049*fine+.25*soot+.13*pits-.089*dry
    metal=.945-.48*soot-.17*pits+.094*dry
    orm=np.stack((ao,rough,metal),axis=-1)
    return tuple(np.uint8(np.rint(255.*_clamp(im))) for im in (rgb,orm,normal))

def register(r, quick):
    tile='snuff_latten'
    if not quick and tile not in r.textures:r.textures[tile]=skin()
    for name,metal,rough,scale in (('snuff_cast',.92,.92,.50),('snuff_inlay',.04,1.,.26)):
        if name in r.materials:continue
        r.material(name,'FFFFFF',metal,rough if not quick else .44,None if quick else tile)
        if not quick:r.materials[name]['normalTexture']['scale']=scale
