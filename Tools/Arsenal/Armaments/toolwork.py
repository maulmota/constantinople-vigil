"""A shared PBR atlas for the exposed wood, forgings and mounts on the three arms.

The long direction of each grain follows U. Most colours come from the vertex
data. The larger wood and steel fields use their own pigment and oxide colours.
"""
import io
from functools import lru_cache
import numpy as np
from scipy.ndimage import gaussian_filter, map_coordinates
from PIL import Image

WIDTH=1024
PAD=6
# Origin is upper left. Each island includes an extruded gutter.
CELLS={
    'grain':(0,0,1024,256),
    'fold':(0,256,512,512),
    'chase':(512,256,512,256),
    'blue':(512,512,512,256),
    'hone':(0,768,512,256),
    'skin':(512,768,256,256),
    'glass':(768,768,128,128),
    'cord':(896,768,128,128),
    'weave':(768,896,128,128),
    'foil':(896,896,128,128)
}
ISLAND={'olive_wood':'grain','hammered_steel':'fold',
        'brass':'chase','bronze':'chase','iron':'blue','edge':'hone','brushed':'hone',
        'wood':'grain','hide':'skin','rope':'cord','gem':'glass','enamel':'glass',
        'trim':'foil','cloth':'weave','silk':'weave'}
NAME='Vigil Toolwork'

def coords(key,uv):
    i=ISLAND[key.split(':')[0]]
    x,y,w,h=CELLS[i]
    return (np.array([x,y])+PAD+.5+np.clip(uv,0.,1.)*[w-2*PAD-1,h-2*PAD-1])/WIDTH

def unit(n):
    return (n-n.mean())/(n.std()+1.e-12)

def band(x,w):
    return np.exp(-np.square(x/w))

def flake(a,threshold=1.):
    return np.clip(a-threshold,0.,1.)

def pigment(rgb):
    return np.frombuffer(bytes.fromhex(rgb),dtype=np.uint8).astype(float)/255.

def blend(a,b,t):
    t=np.asarray(t)[...,None]
    return a*(1.-t)+b*t

def tile(name,index):
    x0,y0,width,height=CELLS[name]
    w=width-2*PAD
    h=height-2*PAD
    rng=np.random.default_rng(120723+index*617)
    U=rng.uniform
    y,x=np.mgrid[0:h,0:w]
    def noise(a,b=None):
        return unit(gaussian_filter(rng.standard_normal((h,w)),(a,a if b is None else b),mode='wrap'))
    micro=noise(.3)
    haze=noise(1.5)
    clouds=noise(7.)
    broad=noise(18.)
    wash=noise(32.)
    whites=np.ones((h,w,3))
    ao=.985+.007*micro
    metal=np.zeros_like(micro)
    light=.94+.017*micro+.016*haze+.008*clouds
    relief=.026*micro+.049*haze
    if name=='grain':
        # Quarter-sawn olive. The annual bands taper about the burl and
        # contain much finer open vessels on the direction of the cut.
        knots=[(.13,.37,1.2),(.58,.76,.76),(.93,.59,.9)]
        swirl=y+5.2*np.sin(.012*x+.014*y)+3.6*np.sin(.022*x-.017*y)
        swirl+=5.5*noise(17,58)+2.1*noise(4,23)+.66*noise(1.6,7.5)
        burl=np.zeros_like(micro)
        knot=burl.copy()
        for a,b,s in knots:
            dx=(x-w*a)/(70.*s)
            dy=(y-h*b)/(17.*s)
            rr=np.sqrt(dx**2+dy**2)
            swirl+=18.*dy*np.exp(-.80*rr**2)
            burl+=np.exp(-3.1*rr**2)*(.53+.47*np.sin(19.*rr+.4*haze))
            knot+=np.exp(-17.*rr**2)
        phase=.257*swirl+.003*x+2.6*np.sin(.073*swirl+.0021*x)
        early=band(np.sin(phase),.28)
        late=band(np.sin(phase+.27),.33)
        heart=np.cos(phase*.34+1.3*np.sin(.043*swirl))
        fiber=map_coordinates(noise(.44,15),[swirl,x],order=1,mode='wrap')
        split=map_coordinates(noise(.32,4.2),[swirl,x],order=1,mode='wrap')
        pores=flake(-split+.27*haze+.14*micro,1.19)
        stain=.051*clouds+.071*broad+.050*wash+.094*heart+.079*fiber
        value=.471+stain-.231*early+.126*late-.15*pores-.28*burl-.34*knot+.013*micro
        col=blend(pigment('301407'),pigment('F6B86C'),np.clip(value+.093,0.,1.))
        col=blend(col,pigment('C6B27E'),np.clip(.056*noise(5.2,31.),0.,.23))
        relief=.081*fiber-.21*early-.32*pores+.031*micro-.31*knot-.15*burl+.074*haze
        rough=.523+.053*clouds+.049*broad+.062*early+.091*pores-.03*late+.018*split
        ao-=.19*pores+.068*early+.15*burl
    elif name in ('fold','chase','blue','hone'):
        brushed=name=='hone'
        wrought=name=='fold'
        brass=name=='chase'
        # Hammer lenses, opposing polishing passes, flecks of black scale
        # and a few long tool cuts. The lips are built in the height field.
        brush=noise(.34,19. if brushed else 8.4)
        filings=noise(.38,2.7)
        pit=flake(-1.06*haze+.40*clouds+.46*micro,1.58)
        pit=np.maximum(pit,.77*flake(.84*micro-.38*clouds,1.72))
        score=np.zeros_like(micro)
        lip=score.copy()
        for k in range(100 if wrought else 54):
            a=U(-.46,.46) if k%4 else U(-1.7,1.7)
            cx,cy=U(0.,w),U(0.,h)
            length=U(6.,41.)*(1.58 if brushed else 1.)
            thick=U(.28,.86)
            bound=int(2.*length+4)
            idx=np.s_[max(0,int(cy)-bound):int(cy)+bound,max(0,int(cx)-bound):int(cx)+bound]
            q=x[idx]-cx;v=y[idx]-cy
            d=q*np.sin(a)+v*np.cos(a)
            t=q*np.cos(a)-v*np.sin(a)
            curve=d+.0012*t*t
            taper=band(t,length)*U(.33,.99)
            score[idx]+=band(curve,thick)*taper
            lip[idx]+=band(curve-.98,thick*.88)*taper
        hammered=unit(.42*noise(2.8)+.38*noise(4.7)+.35*noise(9.7))
        if wrought:
            ox=np.clip(.215*clouds+.137*broad+.109*haze-.27,0.,.47)
            depth=unit(.48*noise(3.7)+.36*noise(8.8))
            line=y+.133*x+3.4*depth+4.1*clouds+5.8*wash
            fold=band(np.sin(.114*line+.41*np.sin(.101*y)),.245)
            t=.574+.045*hammered+.024*clouds+.022*wash+.021*brush+.018*micro-.036*fold
            t-=.3*pit+.21*score-.14*lip
            col=blend(pigment('38444C'),pigment('D9DAD0'),np.clip(t,0.,1.))
            col=blend(col,pigment('704025'),ox*.78)
            relief+=.19*hammered+.14*depth-.034*fold
            rough=.397+.022*clouds+.009*haze+.014*hammered+.015*brush+.08*ox
            metal=.89-.34*ox
        else:
            ox=np.clip(.185*clouds+.163*broad+.077*haze-.238,0.,.55)
            light+=.035*hammered+.029*wash+.025*brush+.028*filings-.234*pit-.235*score+.118*lip-.021
            col=whites*light[...,None]
            if brass:
                col=blend(col,np.array([.13,.67,.61]),ox*.89)
            elif name=='blue':
                col=blend(col,np.array([.71,.59,.42]),ox)
            rough=(.286 if brushed else .347 if brass else .409)+.029*clouds+.017*haze+.037*brush+.12*ox
            metal=(.923 if brushed else .866)-.23*ox
            relief+=hammered*(.068 if brushed else .202)
        relief+=.052*brush+.041*filings-.355*pit-.34*score+.13*lip
        ao-=.24*pit+.145*score
        rough+=.121*pit+.074*score-.061*lip+.016*micro
        metal-=.148*pit
    else:
        if name=='skin':
            crease=band(.17*broad+clouds+.26*haze,.23)
            light+=.043*micro+.036*haze-.109*crease+.034*broad
            rough=.522+.058*clouds+.037*micro+.06*crease
            relief+=.091*haze-.168*crease
        elif name=='cord' or name=='weave':
            strand=np.sin(.89*y+.22*x) if name=='cord' else np.sin(1.36*x)*np.sin(1.51*y)
            light+=.09*strand
            rough=.69+.047*micro
            relief+=.146*strand
        elif name=='glass':
            veil=band(broad+.22*haze,.074)
            light+=.029*broad-.052*veil
            rough=.212+.025*clouds+.014*micro
            relief*=.28
            metal+=.22
        else:
            rough=.43+.033*micro
            metal+=.49
        col=whites*light[...,None]
    dy,dx=np.gradient(relief)
    normal=np.stack((-dx,dy,np.ones_like(dx)),axis=-1)
    normal/=np.linalg.norm(normal,axis=-1,keepdims=True)
    maps=[col,np.stack((ao,rough,metal),axis=-1),.5+.5*normal]
    return [np.pad(np.rint(np.clip(p,0.,1.)*255.).astype('uint8'),((PAD,PAD),(PAD,PAD),(0,0)),mode='edge') for p in maps]

@lru_cache(None)
def maps():
    channels={name:np.zeros((WIDTH,WIDTH,3),dtype='uint8') for name in ('Base','ORM','Normal')}
    for j,(key,(x,y,w,h)) in enumerate(CELLS.items()):
        for dest,part in zip(channels.values(),tile(key,j)):
            dest[y:y+h,x:x+w]=part
    output={}
    for k,a in channels.items():
        buf=io.BytesIO()
        im=Image.fromarray(a)
        if k=='Base':
            im.save(buf,format='JPEG',quality=96,subsampling=0)
            mime='image/jpeg'
        else:
            im.save(buf,format='PNG',compress_level=5)
            mime='image/png'
        output[k]=(buf.getvalue(),mime)
    return output

def finish(w):
    tex={k:w.tex(NAME+' '+k,content,mime) for k,(content,mime) in maps().items()}
    pbr=dict(baseColorFactor=[1.,1.,1.,1.],roughnessFactor=1.,metallicFactor=1.,
             baseColorTexture=tex['Base'],metallicRoughnessTexture=tex['ORM'])
    return w.add('materials',dict(name=NAME,pbrMetallicRoughness=pbr,doubleSided=True,
                                  occlusionTexture=tex['ORM'],normalTexture={**tex['Normal'],'scale':.78}))
