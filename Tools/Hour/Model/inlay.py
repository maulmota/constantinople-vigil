"""Salt blooms in the cast seams, planished foil and dark blue ground enamel.
All maps originate here. Neither illumination nor contact shadows in albedo.
"""
from workshop import *
from scipy.ndimage import gaussian_filter
from scipy.spatial import cKDTree

# Name, tint, metal and roughness multipliers, shared tile, normal gain, emission.
SURFACES={
 'brass': ('DFA84F',.91,.59,'sheet',.43,None),
 'gold': ('FFD584',.92,.41,'leaf',.26,None),
 'bronze': ('99683F',.94,.77,'casting',.66,None),
 'iron': ('443D36',.73,.79,'sheet',.41,None),
 'ivory': ('F8E4B7',.02,.72,'bone',.34,None),
 'enamel': ('244878',.17,.38,'enamel',.36,None),
 'glass': ('3678C6',.12,.235,'enamel',.17,('204BB4',.29)),
 'pearl': ('FFF1CB',.04,.41,'bone',.21,('FFDDA3',.83)),
 'sunfire': ('FFBD4D',.65,.44,'leaf',.29,('FFAA28',2.85)),
 'focus': ('7DCFEE',.15,.24,'enamel',.24,('51BDFF',2.12)),
 'shade': ('0B182A',.21,.48,'enamel',.29,None)
}

def tile(id):
    n={'sheet':512,'leaf':384,'casting':640,'enamel':512,'bone':320}[id]
    rng=np.random.default_rng({'sheet':901,'casting':821,'leaf':143,'bone':421,'enamel':104}[id])
    v,u=np.indices((n,n),dtype='f4')/n
    a,b,c,d,e=[noise(rng,n,k) for k in [5,15,34,87,203]]
    grit=rng.standard_normal((n,n),dtype='f4')
    def pack(v):return np.rint(saturate(v)*255).astype('u1')
    if id in ('sheet','casting','leaf'):
        # Tool marks cut across broad age stains. A torn scrape affects the
        # same texels in colour, metal and the height derivative.
        brush=.4*np.sin(tau*(103*v+.15*c+.05*d))+.6*np.sin(tau*(173*v+.2*a+.11*e))
        rough=id=='casting'
        strokes=np.zeros_like(v)
        for _ in range(95 if rough else 57):
            x,y=rng.random(2);r=rng.uniform(.012,.123);theta=rng.normal()*.18
            dx=(u-x+.5)%1-.5;dy=(v-y+.5)%1-.5
            scratch=saturate(1-abs(dy-dx*theta-.00033*d)*n*.71)*saturate((r-abs(dx))*76)
            strokes=np.maximum(strokes,scratch)
        bowls=cKDTree(rng.random((750 if rough else 414,2)),boxsize=1.).query(
            np.stack(((u+.001*b)%1.,(v+.001*c)%1.),axis=-1).reshape(-1,2))[0].reshape(n,n)*24.
        tool=np.exp(-bowls**2*5.)
        corrosion=smooth((.43*a+.48*b+.34*c+.19*d+.12*e+.056*grit-(.40 if rough else 1.00))*2.83)
        if id=='leaf':corrosion*=.12
        pit=saturate(.67*d+.48*e+.19*grit-1.43)
        oxide=np.array([.208,.723,.674]) if rough else np.array([.37,.77,.68])
        grain=.91+.047*c+.032*d+.038*e+.024*grit+.019*brush-.12*tool-.22*pit+.16*strokes
        if id=='leaf':grain=.969+.021*c+.016*grit-.036*tool+.04*strokes
        color=mix(grain[...,None]*np.array([1.,.972,.905]),oxide,corrosion[...,None])
        h=-tool*(.77 if rough else .39)+.065*c+.030*d+.032*e+.018*grit+.022*brush-.37*pit-.19*strokes+.14*corrosion
        metal=.986-.72*corrosion-.24*pit
        rho=.734+.079*b+.057*d+.04*grit+.21*corrosion-.22*strokes
    elif id=='enamel':
        bubbles=saturate(.73*c+.45*e+.32*grit-1.83)
        gold=saturate(.72*e+.31*grit+.41*a-1.62)
        grain=.90+.058*a+.047*b+.064*c+.05*d+.036*grit
        color=grain[...,None]*np.array([.90,.968,1.])+.17*gold[...,None]-.21*bubbles[...,None]
        h=.16*a+.11*b+.06*c+.022*e-.21*bubbles+.034*gold
        metal=np.ones_like(a)
        rho=.77+.08*a+.046*e+.18*bubbles
    else:
        vein=np.exp(-np.abs(np.sin(tau*(11*u+.63*a+.16*b+.088*c+.042*d)))*12)*saturate(.31+.48*a)
        grain=.958+.016*a+.014*b+.012*grit-.13*vein
        color=grain[...,None]*np.array([1.,.986,.94])
        h=.073*c+.02*e+.013*grit-.12*vein
        rho=.78+.06*c+.031*grit
        metal=np.ones_like(a)
    x=np.roll(h,1,1)-np.roll(h,-1,1)
    y=np.roll(h,-1,0)-np.roll(h,1,0)
    normal=.5+.5*unit(vec(x,y,np.full_like(h,.87)))
    cavity=.99+.19*(h-gaussian_filter(h,2.75,mode='wrap'))
    return pack(color),pack(vec(cavity,rho,metal)),pack(normal)

def register(r,quick=False):
    for m,(color,metal,rho,id,strength,emission) in SURFACES.items():
        if not quick and id not in r.textures:r.textures[id]=tile(id)
        r.material(m,color,metal,rho,None if quick else id,glow=emission)
        if not quick:
            entry=r.materials[m]
            entry['normalTexture']['scale']=strength
            if emission:entry['emissiveTexture']=dict(entry['pbrMetallicRoughness']['baseColorTexture'])
    return r
