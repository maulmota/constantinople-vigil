"""Local facial atlas, pressure strokes, directional shading and skin relief.

The inherited Body04 head has a continuous main lip, brow and forehead chart.
Coordinates below are measured in half-resolution UV units relative to the
symmetry line, positive right in the viewer.  Facial paint runs at 4096.
"""
from dataclasses import dataclass
import math
import cv2
import numpy as np
from scipy.interpolate import CubicSpline

cv2.setNumThreads(3)
F32 = np.float32
S = 2
U0,U1,V0,V1 = 711,1315,250,900
WIN = np.s_[V0:V1,U0:U1]
HIGH = np.s_[V0*S:V1*S,U0*S:U1*S]
X0 = 1013.
W,H = (U1-U0)*S,(V1-V0)*S

def sat(x):
    return np.clip(x,0.,1.)

def gate(x):
    q=sat(x)
    return q*q*(3.-2.*q)

def bell(x,w=1.):
    return np.exp(-np.square(x/w))

def gauss(a,sig,y=0):
    return cv2.GaussianBlur(a,(0,0),float(sig),sigmaY=float(y))

def small(a):
    return cv2.resize(a,(W//S,H//S),interpolation=cv2.INTER_AREA)

def plus(dst,mask,tint):
    for k,val in enumerate(tint):
        if val:
            dst[:,:,k] += mask*val

def apply(dst,mask,tint):
    for k,val in enumerate(tint):
        dst[:,:,k] += mask*(val-dst[:,:,k])

def newmask():
    return np.zeros((H,W),np.uint8)

def texture(mask,soft=.25):
    f=mask.astype('f')*(1./255.)
    return gauss(f,S*soft) if soft>0 else f

def path(mask,pts,width,alpha=1.,taper=(.25,.2),wiggle=0.,rng=None):
    """Paint a continuous variable-width cubic stroke. Width is diameter."""
    p=np.asarray(pts,dtype='f')
    length=np.r_[0,np.linalg.norm(np.diff(p,axis=0),axis=1).cumsum()]
    if length[-1]<.1 or np.any(np.diff(length)<.001):
        return
    n=min(180, max(6,int(length[-1]*.85+2)))
    s=np.linspace(0,1,n)
    if len(pts)==2:
        points=p[0,:]+(p[1,:]-p[0,:])*s[:,None]
    else:
        points=CubicSpline(length/length[-1],p,bc_type='natural')(s)
    tangent = np.gradient(points,axis=0)
    normal=tangent[:,::-1]*(-1.,1.)
    normal/=np.maximum(np.linalg.norm(normal,axis=1,keepdims=True),1.e-5)
    weight=gate(np.minimum(s/max(.001,taper[0]),(1-s)/max(.001,taper[1])))
    if wiggle:
        perturb=rng.standard_normal((1,n))
        perturb=cv2.GaussianBlur(perturb,(7,1),1.65)
        points+=normal*(wiggle*perturb.ravel())[:,None]
        weight*=np.clip(1.+rng.normal(0,.135,n),.5,1.4)
    delta=normal*((.012+.488*weight)*width)[:,None]
    uv=np.r_[points+delta,(points-delta)[::-1]]
    ij=np.round((((X0-U0,-V0)+uv*(-1,1))*S-.5)*16.).astype('i')
    cv2.fillPoly(mask,[ij],int(np.clip(alpha*255.,1,255)),lineType=cv2.LINE_AA,shift=4)

def specks(rng,num,size,anisotropy=1.):
    """Broken skin islands. Density and direction depend on the feature."""
    x=rng.integers(0,W,num)
    y=rng.integers(0,H,num)
    a=np.zeros((H,W),'f')
    a[y,x]=rng.uniform(.3,1.,num)
    return sat(gauss(a,size*S,size*S*anisotropy)*(2.*math.pi*size*size*S*S*anisotropy))

@dataclass(frozen=True)
class Palette:
    seed:int
    skin:tuple
    brows:tuple
    age:float
    sun:float
    reddening:float
    beard:float=0.

PALETTES={
    'eudokia':Palette(713,(175,118,91),(40,25,19),.63,.74,.76),
    'ragna':Palette(1607,(205,152,129),(90,46,26),.51,1.0,.95),
    'irene':Palette(2783,(191,137,105),(46,30,22),.71,.65,.53),
    'yusuf':Palette(3013,(158,98,72),(53,39,35),.94,.83,.52,1.),
    'thekla':Palette(4759,(172,110,82),(72,49,40),1.,.85,.58),
    'niketas':Palette(6833,(175,119,89),(35,25,21),.41,.66,.57,.56)
}

class Canvas:
    def __init__(self,name,base,orm,norm):
        self.name=name
        self.palette=PALETTES[name]
        self.rng=np.random.default_rng(self.palette.seed)
        self.x=X0-(U0+(np.arange(W,dtype='f')+.5)/S)[None,:]
        self.a=np.abs(self.x)
        self.y=(V0+(np.arange(H,dtype='f')+.5)/S)[:,None]
        self.neg=(self.x<0).astype('f')
        self.edge=gate((293-self.a)/59)*gate((873-self.y)/98)*gate((self.y-276)/78)
        self.norm=norm[:,:,:3].copy()
        self.orm=orm[:,:,:3].copy()
        self.atlas=cv2.resize(base[:,:,:3],(4096,4096),interpolation=cv2.INTER_CUBIC)
        self.rgb=self.atlas[HIGH].astype('f')
        self.height=np.zeros((H,W),'f')
        self.occlusion=np.zeros((H,W),'f')
        self.rough=np.zeros((H,W),'f')
        self.medium=self.field(5.5)
        self.macro=self.field(21)
        self.fine=self.field(1.25)

    def spots(self,x,y,rx,ry):
        return bell(self.a-x,rx)*bell(self.y-y,ry)

    def spot(self,x,y,rx,ry):
        return bell(self.x-x,rx)*bell(self.y-y,ry)

    def field(self,pitch,v=1.):
        a=self.rng.standard_normal((max(2,int(round(H/(S*pitch*v)))),max(2,int(round(W/(S*pitch))))),dtype='f')
        a=cv2.resize(a,(W,H),interpolation=cv2.INTER_CUBIC)
        return np.clip(a/np.std(a),-3.,3.)

    def draw(self,mask,pts,w,alpha=1.,ends=(.25,.2),noise=.0):
        if self.name!='eudokia' and noise>0.:
            # Follow each brow or smile-line asymmetry. Features nearest to
            # the vermilion and eyelid retain their rig contacts.
            sign={'ragna':1.,'irene':-.65,'thekla':.76,'niketas':-.83,'yusuf':.9}[self.name]
            phase=(self.palette.seed%131)*.063
            pts=[(x+min(abs(x)/100.,1.)*(1.65*np.sin(y*.063+phase)+1.73*sign),
                  y+min(1.,abs(y-416)/105.)*(.91*np.sin(x*.054+phase)+sign*np.tanh(x/35.)*1.63+
                    np.clip((y-651.)/34.,0.,1.)*3.5*np.sin(y*.031+phase))) for x,y in pts]
        path(mask,pts,w,alpha,ends,noise,self.rng)

    def dye(self,mask,tint):
        plus(self.rgb,mask,tint)

    def paint(self,mask,tint):
        apply(self.rgb,mask,tint)

    def groove(self,mask,colour=(-35,-32,-24),depth=1.,soft=.51):
        """Cut a fold with a rounded edge and absorbed colour near the bottom."""
        line=texture(mask,soft)
        broad=gauss(line,3.85)
        narrow=gauss(line,1.55)
        self.dye((.92*line+.65*narrow-.44*broad)*np.clip(1.+.12*self.fine,.4,1.4),colour)
        self.height+=depth*(.23*broad-.45*narrow-.19*line)
        self.occlusion+=depth*(.045*broad+.043*narrow)
        self.rough+=.042*narrow
        return line

    def complexion(self):
        x,a,y=self.x,self.a,self.y
        spot=self.spots
        archer=self.name=='eudokia'
        palette=self.palette
        aged=self.name=='thekla'
        forehead=spot(4,742,150,83)
        cheek=spot(151,537,94,66)
        eye=spot(103,625,78,36)
        nose=spot(5,543,39,56)
        lip=spot(0,416,65,31)
        chin=spot(0,356,71,25)
        nasal=spot(0,551,25,94)
        jaw=spot(124,422,115,77)
        beard=(.79*jaw+.78*chin+spot(21,454,43,20))*palette.beard
        sun=sat(.23+.97*cheek+.54*forehead+.74*nose-.21*eye-.33*lip)
        thin=sat(eye+.6*lip)
        if archer:
            # Rebuild her worn olive complexion. Keep non-facial UV islands untouched.
            self.paint(gate((231.-a)/42.)*gate((y-310.)/48.)*gate((830.-y)/75.),palette.skin)
            self.dye(eye,(-20,-15,-12))
            self.dye(spot(103,624,55,18),(-33,-26,-19))
            self.dye(spot(103,592,57,19),(-5,-4,-3))
            self.dye(spot(156,626,54,56),(-7,-7,-8))
            self.dye(spot(18,501,20,10),(-16,-18,-14))
            self.dye(spot(0,487,45,13),(-15,-17,-13))
            self.dye(spot(0,369,46,10),(-20,-18,-13))
            self.dye(spot(163,461,88,52),(-6,-6,-5))
            self.dye(spot(0,454,27,21),(4,-2,-4))
            self.dye(spot(9,500,5,19),(-6,-6,-7))
            self.dye(spot(88,637,56,15),(-5,-10,-7))
            self.dye(spot(1,630,28,44),(-4,-6,-4))
            self.dye(spot(47,574,13,75),(-7,-8,-7))
            self.dye(spot(76,571,44,24),(6,3,2))
        # Patchy red and yellow undertones, more rapid transition across the cheekbone.
        p=self.medium
        cloud=self.macro
        fine=self.fine
        tiny=self.field(.63)
        amt=.48 if aged else (.75 if self.name=='yusuf' else (.90 if archer else 1.))
        flush=sat(cheek*.77+nose*.82+forehead*.09+chin*.2)
        self.dye(flush*palette.reddening*(1.+.09*cloud+.125*p),(8.,-5.,-3.5))
        self.dye(nasal*(.98+.125*cloud),(4.,-.6,-1.4))
        self.dye(eye*.65+spot(85,590,56,21)*.63,(-4.,-5.,-1.))
        self.dye((.82*cloud+.34*p)*amt,(4.7,4.,2.85))
        self.dye((self.field(11)+.82*self.field(3.3))*amt,(1.8,-1.6,-2.15))
        self.dye((p*3.5+fine*4.5+tiny*5.7)*amt*(1.-.39*thin),(1.,.89,.75))
        bronze=(sat((self.field(13)-.48)*.75)+sat((p-.60)*.78)+.4*sat((fine-.65)*.98))
        self.dye(sun*bronze*palette.sun*amt,(-10.2,-12.,-10.6))
        # Pores and closed comedones are smaller and shallower around the eyes.
        pores=specks(self.rng,43000,.475,1.065)
        ridge=specks(self.rng,18480,.66,1.31)
        large=specks(self.rng,4900,1.07,.94)
        pq=sat(.50+.37*nose+.21*cheek+.15*jaw+.16*forehead-.42*thin)
        pore=(pores+.73*ridge+.37*large)*pq
        self.dye(pore*amt,(-38.,-35.,-29.))
        self.dye((gauss(pore,2.15)-pore*.36)*amt,(21.,17.,14.))
        self.height+=pq*(.026*p+.027*fine+.047*tiny)-pore*.42
        self.height+=.15*gauss(pore,2.75)
        self.occlusion+=.054*pore
        # Hundreds of irregular lentigines, some tightly clustered amid paler flecks.
        sun*=np.clip(.82+cloud*.26+self.field(19)*.22,.11,1.27)
        freckles=(specks(self.rng,1750,1.55,.86)+.72*specks(self.rng,2300,.92,1.26)+
                  .72*specks(self.rng,610,2.06,1.14))
        m=freckles*sun*palette.sun*amt
        self.dye(m,(-42.,-46.,-38.))
        self.dye(specks(self.rng,2450,1.33,.97)*sun*amt,(13.,11.,9.5))
        self.rough+=.7-.1*forehead-.135*nose-.027*cheek-.04*eye-.045*chin-.09*lip
        self.rough+=.023*self.field(8.5)+.028*p+.038*fine+.025*tiny+.045*pore+.035*beard
        self.rough-=.032*sat(freckles)
        self.height+=.016*self.field(3.5)+.025*cloud

    def finish(self):
        owned=self.edge
        if self.name!='eudokia':
            # Retain the quieter pigment of the existing life studies.
            gain={'ragna':.65,'irene':.67,'thekla':.52,'niketas':.65,'yusuf':.73}[self.name]
            old=self.atlas[HIGH].astype('f')
            self.rgb=old+gain*(self.rgb-old)
        rgb=self.atlas[HIGH]
        rgb[:]=np.clip(rgb+(self.rgb-rgb)*owned[...,None]+.5,0,255).astype('uint8')
        confidence=small(owned)
        # Retain the anatomical tangent frame. One height unit is one inherited
        # chart unit. Positive green uses the glTF OpenGL convention.
        h=small(gauss(self.height,.69)*owned)
        dy,dx=np.gradient(h)
        n=self.norm[WIN].astype('f')
        gain=.29 if self.name=='eudokia' else .63
        orig=(n[:,:,:2]-127.5)/127.5
        orig*=1.-(1.-gain)*confidence[...,None]
        nx=orig[:,:,0]-1.03*dx
        ny=orig[:,:,1]+1.03*dy
        z=1./np.sqrt(1.+nx*nx+ny*ny)
        unit=np.dstack([nx*z,ny*z,z])
        final=np.rint(127.5*unit+127.5)
        self.norm[WIN]=np.clip(n+(final-n)*confidence[...,None],0.,255.).round().astype('uint8')
        if self.name=='eudokia':
            # The original body normal was unusually coarse where it reaches
            # the ear and lower jaw. Smooth only that residual outer region.
            retained=np.zeros((2048,2048),'f')
            retained[WIN]=confidence
            row,col=np.ogrid[:2048,:2048]
            side=gate((535.-abs(col-X0))/117.)*gate((row-127.)/75.)*gate((889.-row)/158.)
            weight=.81*(1.-retained)*side
            norm=self.norm.astype('f')
            nx=(norm[:,:,0]-127.5)*(1.-weight)
            ny=(norm[:,:,1]-127.5)*(1.-weight)
            nz=np.sqrt(np.maximum(0.,127.5**2-nx*nx-ny*ny))
            selected=weight>.001
            self.norm[selected]=np.rint(127.5+np.column_stack([nx[selected],ny[selected],nz[selected]])).clip(0,255).astype('uint8')
        orm=self.orm[WIN]
        rough=np.clip(small(self.rough),.36,.87)
        orm[:,:,1]=np.rint(orm[:,:,1]+confidence*(rough*255.-orm[:,:,1])).astype('uint8')
        ao=1.-np.clip(small(self.occlusion),0.,.32)*confidence
        orm[:,:,0]=np.rint(orm[:,:,0]*ao).astype('uint8')
        return self.atlas,self.orm,self.norm
