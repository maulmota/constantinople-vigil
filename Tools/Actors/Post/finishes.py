"""Physical surface recipes for the narthex practice pell. All layers are procedural."""
import numpy as np
from scipy.ndimage import gaussian_filter
from scipy.spatial import cKDTree
from studio import noise,unit,vec,saturate,smooth,mix,tau

def maps(color,height,rough,metal=1.,cavity=None):
    dx=np.roll(height,-1,1)-np.roll(height,1,1)
    dy=np.roll(height,-1,0)-np.roll(height,1,0)
    normal=.5+.5*unit(vec(-dx,dy,np.ones_like(dx)))
    ao=.975+.14*(height-gaussian_filter(height,4,mode='wrap')) if cavity is None else cavity
    orm=vec(ao,rough,metal)
    base=np.broadcast_to(color[...,None],orm.shape) if color.ndim==2 else color
    return tuple(np.uint8(np.round(255*saturate(x))) for x in (base,orm,normal))

def tile(kind):
    rng=np.random.default_rng({'cedar':17,'hide':53,'hemp':203,'linen':414,'straw':388}[kind])
    size=512
    y,x=np.indices((size,size),dtype='f4')/size
    a,b,c,d=[noise(rng,size,f) for f in (4,15,71,180)]
    grit=rng.normal(size=x.shape).astype('f4')
    if kind=='cedar':
        # Long, meandering growth boundaries and narrow checks below knots.
        u=x+.006*a+.0017*b
        for cx,cy,r in ((.24,.26,.078),(.695,.74,.042),(.82,.16,.034)):
            dx=x-cx
            dy=(y-cy)*.58
            u+=dx*np.exp(-(dx*dx+dy*dy)/(r*r))*2.22
        ring=(np.sin(tau*(32*u+.28*np.sin(tau*u*7)))+1)*.5
        hair=np.sin(tau*(140*u+.21*c))
        split=saturate((.057-abs(np.sin(tau*(7*u+.002*b))))*42)*saturate(.52+b*.45)
        albedo=.78+.067*a+.055*hair-.24*ring**5-.38*split+.05*c+.029*grit
        return maps(albedo,-.37*ring**6+.076*hair-.58*split+.065*grit,.81-.04*hair+.06*d)
    if kind=='hide':
        # Fine pebbled calfskin and wider, folded creases.
        field=rng.random((6500,2))
        dist,_=cKDTree(field,boxsize=1).query(np.stack(((x+.002*b)%1,(y+.003*a)%1),-1),k=2)
        pebble=smooth(139*(dist[...,1]-dist[...,0]))
        fold=np.exp(-abs(a+.16*b+.055*c)*28)*saturate(.6-.56*b)
        crease=np.exp(-abs(b+.075*c)*19)*saturate(.67+a)
        h=.16*pebble-.28*crease-.43*fold+.04*c+.032*grit
        return maps(.78+.048*a+.035*b+.053*pebble-.17*crease-.22*fold+.025*grit,h,.91+.04*d-.13*pebble)
    if kind=='linen':
        sx=(x+.0015*b+.0004*c)*72
        sy=(y+.0016*a+.0004*d)*72
        warp=.5+.5*np.cos(tau*sx)
        weft=.5+.5*np.cos(tau*sy)
        weave=warp*weft+np.where(np.cos(np.pi*sx)*np.cos(np.pi*sy)>0,warp,weft)*.57
        h=.37*weave+.057*c+.066*grit
        return maps(.74+.06*a+.04*b+.088*weave+.041*grit,h,.95+.048*d)
    if kind=='hemp':
        strand=np.sin(tau*(7*x+16*y+.042*c))
        thread=np.sin(tau*(43*x+51*y+.066*d))
        h=.36*strand+.098*thread+.056*grit
        return maps(.81+.085*strand+.055*thread+.041*b+.037*grit,h,.95+.06*d)
    groove=np.sin(tau*(101*x+.058*a+.014*b))
    cuts=saturate((.15-abs(np.sin(tau*(35*x+.1*a+.036*c))))*6.)
    return maps(.82+.12*groove+.05*c+.032*grit-.28*cuts,.22*groove-.38*cuts+.045*grit,.87+.068*d)

def target():
    """A cross cut from four flared petals, sun needles and a madder roundel.
    The worn paint, gilding, impacts and leather share one continuous UV field.
    """
    rng=np.random.default_rng(12081)
    n=1024
    yy,xx=np.indices((n,n),dtype='f4')/(n-1)
    x,y=xx*2-1,1-yy*2
    a,b,c,d=[noise(rng,n,f) for f in (4,23,117,306)]
    fine=rng.normal(size=x.shape).astype('f4')
    r=np.hypot(x,y);angle=np.arctan2(y,x)
    painter=.0021*b+.0016*c+.0011*d
    edge=lambda q:smooth(.5+q*410)
    def band(rad,w):
        return edge(w-abs(r-rad+painter))
    def radial(k,turn=0):
        u=(angle+np.pi/k-turn)%(tau/k)-np.pi/k
        return r*np.cos(u),abs(r*np.sin(u))
    def lozenge(k,pos,height,width,turn=0):
        u,v=radial(k,turn)
        return edge((1-abs(u-pos)/height-v/width)*width+painter)
    def spots(k,pos,width,turn=0):
        u,v=radial(k,turn)
        return edge(width-np.hypot(u-pos,v)+painter)
    def union(*args):
        return np.maximum.reduce(args)
    # Small irregular cuts and rubbed patches concentrated at the central aim.
    cuts=np.zeros_like(r)
    for _ in range(246):
        cx,cy=rng.normal(0,.31,2)
        t=rng.normal(.86,.85)
        span=rng.uniform(.009,.16)
        w=rng.uniform(.0011,.009)*(1.3-.6*min(1.,np.hypot(cx,cy)))
        radius=int(n*(span+.03)/2)
        left=int((1+cx)*n/2);top=int((1-cy)*n/2)
        region=np.s_[max(0,top-radius):min(n,top+radius),max(0,left-radius):min(n,left+radius)]
        qx=x[region]-cx;qy=y[region]-cy
        u=qx*np.cos(t)+qy*np.sin(t);v=qx*np.sin(t)-qy*np.cos(t)
        scar=(1-abs(u)/span-abs(v+.0009*c[region])/w)
        cuts[region]=np.maximum(cuts[region],smooth(scar*2.4)*rng.uniform(.34,1))
    dark=(.70+.079*a+.046*b+.045*c+.037*d+.03*fine)[...,None]*[.57,.304,.164]
    madder=(.93+.054*a+.052*b+.09*c+.05*fine)[...,None]*[.675,.155,.124]
    gold=(.915+.041*a+.051*c+.064*d+.038*fine)[...,None]*[1.,.802,.375]
    # Ring geometry also appears as recessed leather tooling in the normal map.
    field=union(band(.80,.093),band(.39,.288),band(.132,.132))
    u,v=radial(4)
    flares=edge(np.minimum.reduce([.603-u,.067+.37*np.maximum(0.,u-.26)-v,u-.107]) +painter)
    notches=edge(np.minimum(.115-v,u-.535-.72*v)+painter)
    flares*=1-notches
    petals=lozenge(4,.408,.201,.074,np.pi/4)
    rays=lozenge(8,.414,.132,.024,np.pi/8)
    emblem=union(flares,petals,rays,band(.148,.017),band(.653,.012),band(.704,.006),
                 band(.884,.009),spots(8,.555,.023,np.pi/8),spots(4,.207,.029,np.pi/4),
                 lozenge(16,.797,.056,.022),spots(16,.8,.015,np.pi/16))
    sun=union(edge(.124-r+painter),lozenge(8,.121,.072,.022,np.pi/8))
    emblem=union(emblem,sun)
    # The incised centre stays dark, to read from the far end of the vestibule.
    emblem*=1-union(band(.077,.008),edge(.035-r),spots(4,.424,.026))
    worn=saturate(.83*cuts+1.18*saturate((.29-r)*1.47+.41*c+.20*d+.12*b-.51)
                  +.9*saturate(.62*a+.41*c+.25*d-1.22))
    field*=1-worn;emblem*=1-worn
    color=mix(dark,madder,field[...,None])
    color=mix(color,gold,emblem[...,None])
    lip=np.maximum(0,gaussian_filter(cuts,2)-cuts)
    color=mix(color,(.79+.095*d[...,None])*np.array([1.,.732,.47]),cuts[...,None]*.88)
    color+=lip[...,None]*.12
    tooling=union(band(.693,.003),band(.904,.007),band(.942,.004))
    height=.11*d+.048*fine+.31*emblem-.65*tooling+.58*lip-.81*cuts
    return maps(color,height,.765+.052*c+.07*d-.26*emblem+.14*cuts,.055+.57*emblem)

TEARS=[(-.005,1.604,1.03,.019,.0048),(.012,1.589,.79,.009,.0023),(.032,1.637,1.36,.013,.0027)]

def worn_linen():
    """One hand-brushed circle across the woven hood, cut deeply at its centre."""
    rng=np.random.default_rng(10222)
    v,u=np.indices((512,1024),dtype='f4')
    x=(u/1024-.5)*.11*tau
    y=1.761-.274*v/512
    a,b,c,d=[noise(rng,1024,f)[:512] for f in (8,42,129,332)]
    grit=rng.normal(size=x.shape).astype('f4')
    sx=u*136/1024+.091*b+.026*c
    sy=v*60/512+.101*a+.027*d
    warp=.5+.5*np.cos(tau*sx)
    weft=.5+.5*np.cos(tau*sy)
    weave=warp*weft+np.where(np.cos(np.pi*sx)*np.cos(np.pi*sy)>0,warp,weft)*.57
    r=np.hypot(x+.003,y-1.6)
    angle=np.arctan2(y-1.6,x+.003)
    radius=.044+.0015*np.sin(3*angle+.2)+.0013*np.cos(4*angle)+.00076*b+.00038*d
    half=.0068+.0016*np.sin(angle-.3)+.001*np.cos(5*angle)+.00077*c
    paint=smooth(.5+(half-abs(r-radius))/.0016)
    paint*=saturate(.872+.087*a+.18*b+.13*d+.072*grit-.065*weave)
    worn=np.exp(-r*r/.0015)
    tears=np.zeros_like(x)
    marks=[*TEARS]
    for _ in range(24):
        marks.append((rng.normal(-.003,.034),rng.normal(1.6,.025),rng.normal(.72,.57),
                      rng.uniform(.003,.020),rng.uniform(.0004,.0012)))
    for cx,cy,t,length,width in marks:
        dx=(x-cx)*np.cos(t)+(y-cy)*np.sin(t)
        dy=(x-cx)*np.sin(t)-(y-cy)*np.cos(t)
        cut=1-abs(dx)/length-abs(dy+.00046*c+.00035*grit)/width
        tears=np.maximum(tears,smooth(cut*3.3)*min(1.,width*555))
    lip=np.maximum(0,gaussian_filter(tears,2)-tears)
    cloth=(.74+.06*a+.04*b+.088*weave+.041*grit-.174*worn+.19*lip)[...,None]*[.876,.75,.538]
    pigment=(.866+.094*b+.042*grit+.083*weave)[...,None]*[.63,.134,.095]
    color=mix(cloth,pigment,paint[...,None])
    color=mix(color,np.array([.135,.073,.037]),tears[...,None])
    height=.295*weave+.06*c+.055*grit+.15*paint-.87*tears+.86*lip
    return maps(color,height,.95+.04*d-.13*paint)

def finishes(s):
    for name in ['cedar','hide','hemp','straw','linen']:
        s.textures[name]=tile(name)
    s.textures['sun']=target()
    s.material('Oiled cedar','#bd7b47',rough=.85,style='cedar')
    s.material('Oxhide','#ffffff',rough=.8,style='hide')
    s.material('Laid rope','#ead09c',rough=.9,style='hemp')
    s.material('Cut wheaten straw','#f7cf7b',rough=.92,style='straw')
    s.material('Linen','#ffffff',rough=.91,style='linen',double=True)
    s.material('Pilgrim sun','#ffffff',metal=1,rough=1,style='sun')
    s.material('Aged bronze','#cf9350',metal=.81,rough=.65,style='bronze')
    s.material('Bright brass','#ffdc81',metal=.86,rough=.53,style='gold')
    s.material('Blackened iron','#675646',metal=.76,rough=.75,style='iron')
    s.material('Banded stone','#77716a',rough=.92,style='marble')
    s.textures['worn_linen']=worn_linen()
    s.material('Madder on linen','#ffffff',rough=.91,style='worn_linen')
    for k in ('Oxhide','Linen','Pilgrim sun','Madder on linen'):
        s.materials[k]['normalTexture']['scale']=.77
