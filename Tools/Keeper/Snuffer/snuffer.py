"""The Keeper's candle cap.

Model in millimetres, using one rigid +Y staff joint and no bind rotation.
The local contact point is the metal crown that meets the chandelier's bob.
"""
from math import pi,tau
import numpy as np
from scipy.interpolate import PchipInterpolator
from snuff_finish import register

BONE='snuffer'
CAST='snuff_cast'
INLAY='snuff_inlay'
MARKS=dict(snuffGrip=(0.,0.,0.),snuffSupport=(0.,-.480,0.),snuffButt=(0.,-.760,0.),
           snuffRim=(0.,2.420,0.),snuffTip=(0.,2.800,0.))
X,Y,Z=np.eye(3)

def tint(s):
    c=np.frombuffer(bytes.fromhex(s),dtype='u1')/255.
    return np.where(c<=.04045,c/12.92,((c+.055)/1.055)**2.4)

BRASS=tint('CDA263')
GILT=tint('F4CC81')
BRONZE=tint('A2693C')
BURNT=tint('5D4030')
PITCH=tint('2C2A28')
STEEL=tint('545357')
EDGE=tint('A5A19A')
SOOT=tint('191919')
MARROW=tint('F6E8C8')
HIDE=tint('643725')
OIL=tint('3B2420')
THREAD=tint('BA8052')
EBONY=tint('392C25')
COLD=tint('496767')

def xyz(x,y,z):
    return np.stack(np.broadcast_arrays(x,y,z),axis=-1)

def lat(a,y,r):
    return xyz(np.sin(a)*r,y,np.cos(a)*r)

def line(knots,n):
    p=np.asarray(knots)
    d=np.r_[0.,np.cumsum(np.linalg.norm(np.diff(p,axis=0),axis=1))]
    return PchipInterpolator(d,p,axis=0)(np.linspace(0,d[-1],n))

class Model:
    def __init__(self,r):
        self.r=r
        self.offset=np.asarray(r.pivots[BONE])
    def p(self,points):
        return self.offset+.001*np.asarray(points,float)
    def mat(self,m,c):
        # The static clay study drops vertex tints. Retain the design values
        # as material factors in that view, without adding actor materials.
        if hasattr(self.r,'bones'):return m
        rgb=np.asarray(c)
        key=m+'_'+bytes(np.uint8(np.clip(rgb*255.,0.,255.))).hex()
        if key not in self.r.materials:self.r.material(key,rgb,.92 if m==CAST else .04,.45)
        return key
    def lathe(self,rows,color,n=24,m=CAST,shape=None):
        """Ordered section with independently bevelled edges and optional fluting."""
        a=np.linspace(0.,tau,n+1)[None,:]
        y,rad=np.asarray([q[:2] for q in rows],float).T[...,None]
        h=np.array([q[2] if len(q)>2 else 1. for q in rows])[:,None,None]
        # U around the shaft, V along the laid-out section, including the
        # flat ends and the return behind the open rim.
        l=np.r_[0.,np.cumsum(np.hypot(np.diff(y[:,0]),np.diff(rad[:,0])))]
        if shape is not None:y,rad=shape(a,y,rad)
        uv=np.stack(np.broadcast_arrays(a*max(.14,np.max(rad)*.006)/tau,1-l[:,None]*.0025),-1)
        self.r.net(self.mat(m,color),self.p(lat(a,y,rad)),BONE,h*color,uv=uv)
    def collar(self,y,r,w,col,n=18,m=CAST,step=3.):
        t=min(w*.33,step)
        self.lathe([[y-w*.5,r-t,.67],[y-w*.5+t,r,1.12],[y+w*.5-t,r],[y+w*.5,r-t,1.11]],col,n,m)
    def pipe(self,q,w,col,n=6,m=CAST,axis=None,thick=None):
        thin=None if thick is None else np.asarray(thick)*.001
        self.r.sweep(self.mat(m,col),self.p(q),np.asarray(w)*.001,BONE,shade=col,n=n,axis=axis,r2=thin,uvscale=(.18,2.4))
    def bead(self,center,radius,col,n=10,h=5,m=CAST):
        self.r.oval(self.mat(m,col),self.p(center),np.asarray(radius)*.001,BONE,n=n,h=h,shade=col)
    def grid(self,q,col,rev=False,m=CAST,wrap=False):
        self.r.net(self.mat(m,col),self.p(q),BONE,col,reverse=rev,wrap=wrap)

def haft(g):
    # Axially symmetric hide. The two seams pass under the leather at their
    # ends, leaving uninterrupted space for the palms and the low half grip.
    g.lathe([[-679,29],[-600,28],[136,28.8],[225,29.5],[823,25.5],
              [1584,22],[1910,24],[2067,28]],EBONY,18,INLAY)
    g.lathe([[-619,29],[-614,31],[138,31],[144,29]],HIDE,20,INLAY)
    for y0,y1,loops in [(-617,-248,7),(-238,140,7)]:
        u=np.linspace(0,1,loops*16+1)[:,None]
        # Dressed, lapped seam with its pressed edges buried in the hide.
        g.grid(lat(u*tau*loops,y0+(y1-y0)*u+[-1.65,0.,1.65],[30.75,32.,30.75]),
               THREAD,rev=True,m=INLAY)
    g.collar(-243,31.6,12.,OIL,20,INLAY,1.)
    # A cut, drawn-steel counterweight. Its size balances the thin hood.
    def lobes(a,y,r):
        return y,r-(2.45-2.45*np.cos(8*a))*np.clip((r-29)/15.,0.,1.)
    g.lathe([[-760,0],[-757,17],[-743,29],[-731,44],[-713,60],[-692,62],
             [-659,51],[-645,44],[-635,36],[-609,29]],STEEL,32,shape=lobes)
    g.collar(-705,63,14,GILT,24)
    g.collar(-717,60.6,6,BRASS,24)
    g.lathe([[-760,0],[-758,14],[-750,27],[-734,33],[-732,34],[-729,41]],BRASS,20)
    for y in [-644,167]:
        g.lathe([[y-25,37],[y-19,42],[y-11,43],[y-8,39],[y+12,35],[y+18,34],[y+25,29]],BRONZE,18)
        g.collar(y-12.,43.9,8.,GILT)
        g.collar(y+21,35.,7.,GILT)
    for y in (380,1280,1790):
        r=np.interp(y,[225,823,1584,1910],[29.5,25.5,22,24])
        g.lathe([[y-31,r+.2],[y-22,r+3.4],[y+22,r+3.4],[y+31,r+.2]],PITCH,14)
        for j in (-1.,1.):g.collar(y+29.*j,r+5.1,8.,GILT,14)
        g.lathe([[y-11,r+4.],[y+11,r+4.]],MARROW,14,INLAY)
    # Two light-coloured axial strips let the player find the staff on the
    # floor and in the dark nave. Their points taper into the ferrules.
    rows=np.array([220.,365.,410.,800.,1246.,1315.,1584.,1756.,1824.,1906.])[:,None]
    rad=np.interp(rows,[225,823,1584,1910],[29.5,25.5,22.,24.])
    for i in range(4):
        a=i*pi*.5+np.array([-.061,.0,.061])[None,:]+(rows-220.)*.00072
        g.grid(lat(a,rows,rad+np.array([.0,1.1,.0])),BRASS)

def iron_bow(g):
    # The two recurved arms carry the trunnions rather than entering the
    # mouth of the cup. Their gap is left open when viewed from below.
    g.lathe([[1875,23],[1898,29],[1929,31],[1950,36],[1968,38],[1989,44],[2027,45],
             [2055,41],[2066,26],[2074,0]],STEEL,20)
    for y,r,w,c in ((1896,32,10,BRASS),(1964,42,15,GILT),(2007,46,27,BRONZE),(2037,45,9,GILT)):
        g.collar(y,r,w,c,16)
    for s in (-1.,1.):
        # Laterally split bows leave a lantern-shaped void in profile.
        q=line([[s*16,2010,0],[s*49,2064,0],[s*132,2124,2],[s*188,2200,6],
                [s*212,2308,6],[s*213,2420,1],[s*202,2461,0]],15)
        u=np.linspace(0.,1.,len(q))
        w=np.interp(u,[0,.15,.42,.73,.89,1.],[23,18,12,13,17,21])
        g.pipe(q,w,BRASS,8,axis=Z,thick=w*1.08)
        for z in [-1.,1.]:
            key=q+xyz(np.zeros_like(w),0,w*.945*z)
            g.pipe(key,np.minimum(w*.30,4.1),GILT,4)
        # Horizontal bearing through the skirt. Both pin ends remain under
        # the maximum radius of the lip so the contact proxy follows it.
        g.bead([s*211.,2461.,0.],[25.,28.,27.],BRONZE,12,6)
        g.bead([s*231.,2461.,0.],[8.,17.,17.],GILT,12,5)
        g.bead([s*236.,2461.,0.],[3.,10.5,10.5],PITCH,8,4)
    # Encased split behind the broad shoulder.
    g.bead([0,2052,0],[31,44,26],BRASS,14,6)
    for s in (-1.,1.):
        g.bead([0.,2052.,s*21.],[17.,25.,8.],MARROW,10,5,INLAY)

# Bell mouth and scorched innards. The outward radius is sampled along the
# hood's actual taper for the cloisons, so their tips lie flush on the shell.
OUTLINE=np.array([[2424,222],[2442,213],[2475,195],[2519,164],[2560,132],
                  [2600,104],[2643,78],[2675,64],[2701,57],[2718,55],[2723,51]],float)
def hood_radius(y):
    return np.interp(y,OUTLINE[:,0],OUTLINE[:,1])

def hood(g):
    g.lathe(OUTLINE,PITCH,40)
    g.lathe([[2702,0,.31],[2678,42,.38],[2641,65,.43],[2591,91,.5],[2548,121,.59],
             [2493,164,.68],[2442,201,.67],[2421,207,.77],[2414,212,.82],[2414,225,1.0]],SOOT,32,INLAY)
    # The broken-white band is broad enough to survive at fight distance.
    g.lathe([[2402,211],[2402,226],[2406,234],[2411,237],[2432,237],[2438,229],[2441,214]],BRASS,40)
    g.collar(2420,240,12,GILT,40)
    g.lathe([[2429,233],[2435,230],[2441,222],[2463,211],[2468,205],[2469,197]],MARROW,40,INLAY)
    g.lathe([[2462,203],[2464,212],[2468,211],[2472,205],[2474,193]],GILT,40)
    g.lathe([[2399,210],[2400,225],[2403,229],[2409,226],[2411,204],[2412,201]],
            BRONZE,40)
    for i in range(10):
        a=tau*(i+.5)/10.
        # A leaf set into the taper of the cap. Tapered ivory panels and a
        # tall black interval alternate around the full circumference.
        rows=np.array([2470.,2487.,2519.,2559.,2599.,2642.,2674.,2691.])[:,None]
        half=np.array([.067,.151,.184,.172,.145,.106,.056,.011])[:,None]
        for shift,scale,projection,col,m in [(0.,1.,3.8,BRASS,CAST),(4.,.72,5.0,MARROW,INLAY)]:
            y=rows+shift
            angle=a+half*scale*np.linspace(-1.,1.,4)
            h=hood_radius(y)+projection+np.array([-.6,.45,.45,-.6])
            g.grid(lat(angle,y,h),col,m=m)
        # Long dark windows read against the warm rim from a low camera.
        ang=a+pi/10.
        y=rows[:,0]
        g.pipe(lat(ang,y,hood_radius(y)+2.),[5,4,4,3.4,3.,2.6,2.,2.],BRONZE,5)
        g.bead(lat(a,2448.,219.),[5.4,6.2,5.4],BRONZE,7,3)
    # Rounded crown. The contact point is a closed metal cap, at exactly
    # +2.800 m. A smooth approach below the pendant keeps the rim clear.
    g.lathe([[2686,56],[2692,64],[2700,66],[2709,55],[2718,48],[2728,47],
             [2736,52],[2745,43],[2751,26],[2761,22],[2767,19]],BRONZE,24)
    g.collar(2696,66.6,12.,GILT,24)
    g.collar(2724,50.8,16.,MARROW,24,INLAY)
    g.collar(2736,54.1,9.,GILT,24)
    contact_casting(g)

def contact_casting(g):
    # The nave's underside is a 6 mm octagon, open at its centre. A short
    # facet against the rear-left vertex carries the load even there. The
    # centre point remains at the end of the 2.8 metre working axis.
    v=np.array([.525,2.616,.849069490678])/2.8
    x=np.cross(v,Z)
    x/=np.linalg.norm(x)
    z=np.cross(x,v)
    touch=np.array([x,v,z])@((-6./np.sqrt(2.))*(X+Z))
    angle=np.arctan2(touch[0],touch[2])
    a=(angle+np.linspace(0.,tau,21))[None,:]
    q=lat(a,np.array([2750,2758,2764,2771,2779,2791,2796,2800])[:,None],
          np.array([29.,24.,20.,23.,21.,12.,np.hypot(touch[0],touch[2]),0.])[:,None])
    q[-2,[0,-1]]=2800.*Y+touch
    g.grid(q,GILT,wrap=True)

def add(r,quick=False):
    """Append tool geometry only. Parent rig supplies 'snuffer' and sockets."""
    if BONE not in r.pivots:raise KeyError("Keeper rig requires a snuffer joint at snuffGrip")
    register(r,quick)
    g=Model(r)
    haft(g)
    iron_bow(g)
    hood(g)
    return dict(MARKS)
