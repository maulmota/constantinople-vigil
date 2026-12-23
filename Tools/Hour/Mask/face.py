"""The last tooth of the noon clock.

The casting is designed at the bench in millimetres. Public add() converts
once to the project's world metres and assigns every piece to 'mask'.
"""
from math import pi, tau
import numpy as np
from scipy.interpolate import PchipInterpolator
from scipy.spatial.transform import Rotation
from finish import bind as apply_finish

SHELL='face_porcelain'
BLUE='face_cloisonne'
BRASS='brass'
INSET='iron'
EDGES='gold'
RECESS='bronze'
PEARL='pearl'
X,Y,Z=np.eye(3)

def xyz(x,y,z):return np.stack(np.broadcast_arrays(x,y,z),axis=-1)
def square(w,h):return np.meshgrid(np.linspace(0.,1.,w+1),np.linspace(0.,1.,h+1))
def line(coords,count):
    return PchipInterpolator(np.linspace(0.,1.,len(coords)),coords,axis=0)(np.linspace(0.,1.,count))
def unit(v):return np.asarray(v)/np.maximum(1.e-8,np.linalg.norm(v,axis=-1,keepdims=True))
def rotation(x=0.,y=0.,z=0.):return Rotation.from_euler('xyz',[x,y,z],degrees=True).as_matrix()
def bump(x,y,cx,cy,w,h):return np.exp(-((x-cx)/w)**2-((y-cy)/h)**2)

# Outlined like a chased ex-voto. Side planes narrow distinctly below the
# cheekbones so the plaque stays readable in the centre of the mechanism.
BANDS=np.array([
    [-183,14,58],[-178,35,76],[-163,56,91],[-142,76,98],[-116,97,99],
    [-82,113,103],[-51,126,105],[-24,139,107],[2,148,109],[19,146,106],
    [41,142,103],[69,146,108],[101,143,109],[132,133,98],[159,120,84],
    [178,90,66],[190,50,46],[193,16,33]],float)
PROFILE=PchipInterpolator(BANDS[:,0],BANDS[:,1:],axis=0)

def section(y):return PROFILE(np.clip(y,-183.,193.))
def width(y):return section(y)[...,0]
def elevation(x,y):
    W,P=np.moveaxis(section(y),-1,0)
    u=np.clip(abs(x)/W,0.,1.)
    side=np.maximum(0.,1.-u*u)**.64
    g=abs(x)
    # Distinct brow ridge, eye recess, zygomatic arch, philtrum and chin.
    z=19.+(P-19.)*side
    z+=side*(14.*bump(g,y,58.,70.+.18*g,59.,18.)-16.5*bump(g,y,62.,41.,41.,21.)
             +12.*bump(g,y,81.,-5.+.19*g,41.,23.)-13.*bump(g,y,88.,-63.,28.,40.)
             +8.*bump(g,y,4.,-71.,54.,27.)+6.*bump(g,y,24.,-39.,29.,22.)
             -3.8*bump(g,y,3.,-69.,5.,13.)-7.5*bump(g,y,10.,-92.,49.,13.)
             +9.9*bump(g,y,0.,-136.,44.,29.)+8.7*bump(g,y,0.,14.,20.,55.))
    # Rolled flats on the temples, and a lightly asymmetrical chased surface.
    z-=5.6*np.exp(-((u-.80)/.074)**2)*np.exp(-((y+73.)/70.)**2)
    return z+.78*np.sin(x*.032+y*.009)*side

def on(x,y,h=0.):return xyz(x,y,elevation(x,y)+h)

class Carving:
    def __init__(self,r):
        self.r=r
        self.origin=np.asarray(r.pivots['mask'])
    def position(self,p):return self.origin+.001*np.asarray(p)
    def net(self,m,p,v=1.,reverse=False,wrap=False,uv=None):
        self.r.net(m,self.position(p),'mask',v,uv=uv,reverse=reverse,wrap=wrap)
    def bead(self,m,p,r,v=1.,n=10,h=5,angle=None):
        self.r.oval(m,self.position(p),np.asarray(r)*.001,'mask',n=n,h=h,shade=v,rotation=angle)
    def wire(self,m,p,r,v=1.,n=5,cap=False,axis=None,r2=None):
        radius=None if r2 is None else .001*np.asarray(r2)
        self.r.sweep(m,self.position(p),.001*np.asarray(r),'mask',v,n=n,axis=axis,
                     cap=cap,r2=radius,uvscale=(.26,2.3))
    def seam(self,m,p,r,v=1.,n=5,lift=1.,count=17):
        a=line(p,count)
        self.wire(m,on(a[:,0],a[:,1],lift),r,v,n)
    def lozenge(self,m,p,edges,depths,shade=1.,angle=None):
        # Closed bevelled relief. Wind around the outline counterclockwise
        # looking onto the face, then climb from the rear to the front.
        edge=np.asarray(edges,float)
        if np.dot(edge[:,0],np.roll(edge[:,1],-1))<np.dot(edge[:,1],np.roll(edge[:,0],-1)):edge=edge[::-1]
        edge=np.vstack([edge,edge[:1]])
        depth=np.array(depths)
        a=xyz(edge[:,0]*depth[:,1,None],edge[:,1]*depth[:,1,None],depth[:,0,None])
        if angle is not None:a=a@angle.T
        self.net(m,a+p,shade,wrap=True)
    def ribbon(self,m,path,half,depth,shade=1.,n=11):
        # Follow a planar centerline on the casting, with real sloping sides.
        path=line(path,n)
        tangent=unit(np.gradient(path,axis=0))
        side=np.stack((-tangent[:,1],tangent[:,0]),-1)
        u=np.linspace(-1.,1.,5)[None,:]
        b=path[:,None]+side[:,None]*(np.broadcast_to(half,(n,))[:,None]*u)[...,None]
        h=np.array([-1.,.79*depth,depth,.74*depth,-1.])[None,:]
        q=on(b[...,0],b[...,1],h)
        self.net(m,q,np.broadcast_to(np.asarray(shade)*np.array([.67,.94,1.,.96,.71]),q.shape[:2]),reverse=True)
        for j in (0,-1):
            self.r.mesh(m,self.position(q[j]),[[0,1,2],[0,2,4],[2,3,4]],'mask',shade,
                uv=np.array([[.03,.98],[.24,.29],[.50,.02],[.76,.31],[.97,.98]]),reverse=j<0)
        return q[:,2]

def casting(c):
    # The thin sidewall and the rear disc seat in an oval metal receiver.
    # The continuous front itself carries the large facial planes.
    u,v=square(48,40)
    y=-183.+v*376.
    t=u*2.-1.
    x=width(y)*(.84*t+.16*t**3)
    tint=.975-.29*abs(t)**7-.11*bump(abs(x),y,70.,34.,56.,25.)-.085*bump(abs(x),y,73.,-75.,26.,66.)
    uv=np.stack((.5+x/363.,.5-y/407.),-1)
    c.net(SHELL,on(x,y),tint,uv=uv)
    # Trace the exposed rim including the flat lands at the crown and chin.
    edge=np.vstack([np.stack([x[:, -1],y[:, -1]],axis=-1),
                    [[0.,193.]],np.stack([x[::-1,0],y[::-1,0]],axis=-1),[[0.,-183.]]])
    edge=np.vstack([edge,edge[:1]])
    def row(scale,z):return xyz(edge[:,0]*scale,edge[:,1]*scale,z)
    c.net(RECESS,np.stack((row(.0,-18),row(.938,-18),row(.988,-12),row(1.,4))),.77,wrap=True)
    c.net(BLUE,np.stack((row(1.,4),row(1.009,14))),.84,wrap=True)
    c.net(BRASS,np.stack((row(1.009,14),row(1.019,19),row(.995,23))),.96,wrap=True)
    for j in (0,-1):
        ledge=on(x[j],y[j],-.25)
        foot=xyz(x[j],y[j],17.)
        c.net(BRASS,np.stack((foot,ledge)),.68,reverse=j==-1)

def nose(c):
    # A five-plane nose, with a distinct bottom and pairs of carved nares.
    # The bridge starts as a brow facet and ends ahead of the mouth tooth.
    profile=np.array([[-56.,13.,112.],[-50.,20.,131.],[-43.,22.,151.],
        [-36.,21.,160.],[-24.,17.,155.],[4.,14.,139.],[30.,13.,126.],
        [58.,18.,119.],[71.,23.,118.],[86.,23.,114.]],float)
    values=line(profile,19)
    y,w,crest=values.T
    t=np.array([-1.,-.82,-.48,-.30,-.16,0.,.16,.30,.48,.82,1.])[None,:]
    x=w[:,None]*t
    h=crest[:,None]
    z=elevation(x,y[:,None])-1.74
    z+=(h-z)*np.interp(abs(t),[0.,.16,.30,.48,.82,1.],[1.,.996,.967,.701,.129,0.])
    c.net(SHELL,xyz(x,y[:,None],z),.89+.11*(1-abs(t)))
    for s in (-1.,1.):
        c.bead(SHELL,[21.5*s,-40.9,117.],[11.5,10.,13.2],.86,12,6,rotation(y=17*s,z=-14*s))
        c.bead(INSET,[18.*s,-46.9,127.],[7.1,2.94,3.1],.47,9,4,rotation(x=18.,z=-13.*s))
        c.seam(RECESS,[[s*26.,-47.],[s*31.,-53.],[s*37.,-64.],[s*44.,-79.]],
               np.linspace(1.34,.38,9),.54,n=4,lift=.1,count=9)
    c.wire(BRASS,line([[0.,65.,118.5],[0.,32.,126.5],[0.,7.,138.],[0.,-24.,155.9]],14),
           np.linspace(2.24,.55,14),.92,n=5)

def eyes(c):
    # The almond is an actual recessed socket. Narrow polished rims catch
    # moving light above and below two individual luminous pinholes.
    for s in (-1.,1.):
        u,v=square(20,5)
        x=s*(21.+89.*u)
        a=np.sin(pi*u)**.75
        center=33.4+12.*u
        top=center+16.6*a
        low=center-11.3*a
        y=low+(top-low)*v
        c.net(INSET,on(x,y,3.2+3.1*a*np.sin(pi*v)),.26+.17*(1.-a),reverse=s<0)
        for high in [True,False]:
            q=u[0]
            sy=top[0] if high else low[0]
            curve=on(x[0],sy,4.4)
            c.wire(BRASS if high else RECESS,curve,1.55+1.74*a[0],.97 if high else .77,n=6)
            if high:c.wire(EDGES,curve+[0.,.4,2.46],.96,.94,n=4)
        # A cut cobalt rim with a thin incandescent iris, beneath the brow.
        cx=60.7*s
        cz=elevation(cx,40.)+7.8
        R=rotation(y=s*18.,z=6.3*s)
        c.bead(BLUE,[cx,40.,cz],[12.,11.4,4.15],1.,14,6,R)
        c.bead(BRASS,[cx+.75*s,40.,cz+2.66],[8.7,8.66,3.],1.,12,5,R)
        c.bead(PEARL,[cx+1.08*s,40.,cz+4.69],[6.45,8.02,2.94],1.,10,5,R)
        c.bead(INSET,[cx+1.82*s,40.,cz+7.53],[1.69,4.42,.72],.32,7,4,R)
        # Braided rising brows and the narrow underside of the lid.
        ridge=[[s*12.,60.],[s*35.,70.],[s*67.,78.],[s*93.,78.5],[s*122.,65.]]
        q=c.ribbon(BRASS,ridge,1.65+9.6*np.sin(np.linspace(.32,pi-.057,19)),8.8,1.,19)
        c.wire(EDGES,q+[0,1.2,.11],np.linspace(2.4,.72,19),.83,n=5)
        c.seam(RECESS,[[s*27.,28.],[s*47.,18.],[s*73.,18.],[s*101.,32.]],
               .94,.61,n=4,lift=.87,count=12)
        c.seam(EDGES,[[s*31.,24.4],[s*52.,15.],[s*78.,16.5],[s*99.,28.]],
               .79,.87,n=4,lift=.97,count=12)

def mouth(c):
    a,b=square(24,4)
    k=2.*a-1.
    x=k*52.
    taper=(1.-k*k)**.65
    y=-89.8+4.34*taper+1.8*(1.-abs(k))
    top=y+11.6*taper-3.6*np.exp(-(x/8.)**2)
    low=y-10.3*taper
    q=on(x,low+(top-low)*b,2.6)
    c.net(INSET,q,.27)
    for side,edge in ((1.,top),(-1.,low)):
        lift=np.array([4.7,9.2,10.8,6.1,-1.9])[:,None]
        depth=9.7*taper*(1.27 if side<0. else 1.)
        p=on(x,edge+side*b*depth,1.5+(lift-1.5)*taper)
        c.net(BRASS,p,.874 if side>0 else .774,reverse=side<0.)
        c.wire(EDGES,p[2],.55+.66*taper[0],.968,n=4)
    # The broken twelfth tooth is a solid shouldered gear segment, with
    # burnished front facet, chipped root and a stripe of blue vitrified flux.
    tooth=[[-19.,-18.],[-13.,-20.],[-10.,-18.],[-6.,-21.],[8.,-20.],[17.,-18.],
           [20.,-9.],[15.,-6.],[11.,12.],[8.,18.],[-9.,18.],[-12.,12.],[-15.,-5.],[-20.,-9.]]
    center=np.array([0.,-84.7,120.5])
    mount=rotation(x=-8.,z=-16.)
    c.lozenge(BRASS,center,tooth,[[-16.,.0],[-15.,1.],[7.,1.],[19.,.97],[23.,.81],[23.,0.]],1.,mount)
    c.lozenge(EDGES,center,[[-11.,-4.],[11.,-4.],[8.,10.],[6.,14.],[-6.,14.],[-8.,10.]],
              [[22.4,1.],[24.,.95],[24.54,.85],[24.54,.0]],1.,mount)
    # The crenellated root broke across a radial machine slot. A dark score
    # and two flanking witness marks separate it from the polished tip.
    for y in (-9.2,-11.3):
        c.wire(RECESS,line([[-14.,y-.8,22.],[0.,y,23.4],[14.,y+.7,22.]],5)@mount.T+center,
               .91,.41,n=5)
    c.wire(INSET,line([[-5.,-16.,23.],[-5.5,-12.,23.4],[-2.,-9.,23.4],[-4.,-6.,23.]],7)@mount.T+
           center,np.linspace(1.24,.26,7),.47,n=4)
    return tuple((center+mount@np.array([0.,0.,24.55]))*.001)

def cheekbones(c):
    for s in (-1.,1.):
        # Dark vitreous channels follow the cheek plane into the chin joint.
        path=[[s*130.,33.],[s*119.,6.],[s*104.,-22.],[s*83.,-60.],
              [s*65.,-100.],[s*34.,-148.],[s*17.,-167.]]
        n=21
        width=np.interp(np.linspace(0,1,n),[0,.18,.47,.83,1],[1.,8.,10.,4.,1.])
        c.ribbon(BLUE,path,width,4.35,.92,n)
        edge=line(path,n)
        tangent=unit(np.gradient(edge,axis=0))
        normal=np.stack([-tangent[:,1],tangent[:,0]],-1)*s
        for j in (-1.,1.):
            a=edge+normal*(width*.835)[:,None]*j
            c.wire(BRASS if j>0 else EDGES,on(a[:,0],a[:,1],2.63),
                   1.41 if j>0 else .98,.83,n=4)
        c.seam(RECESS,[[s*101.,21.],[s*84.,0.],[s*65.,-12.],[s*43.,-30.]],
               np.linspace(1.9,.37,12),.77,n=4,lift=.27,count=12)
        c.seam(BRASS,[[s*105.,21.],[s*89.,-1.],[s*69.,-14.],[s*48.,-31.]],
               np.linspace(1.86,.67,12),.91,n=4,lift=.9,count=12)
        for x,y,r in [(110.,-11.,3.),(78.6,-69.,2.36),(69.,-91.,1.9)]:
            c.bead(BRASS,on(x*s,y,4.8),[r,r,r*.87],.96,7,4)
    # A dark triangular throat under the lips, a stepped ferrule at the chin.
    for m,n,w,v in [(RECESS,15,2.6,.64),(BRASS,15,1.25,.91)]:
        a=line([[-33.,-119.],[-21.,-118.],[0.,-117.],[21.,-118.],[33.,-119.]],n)
        if m==BRASS:a[:,1]-=4.8
        c.wire(m,on(a[:,0],a[:,1],1.02),w*np.sin(np.linspace(.18,pi-.18,n)),v,n=5)
    c.lozenge(BRASS,[0.,-170.,73.],[[0.,-24.],[26.,-3.],[19.,11.],[0.,19.],[-19.,11.],[-26.,-3.]],
              [[-34.,0.],[-28.,1.1],[12.,1.],[19.,.79],[21.,0.]],.845,rotation(x=-17.))

def headdress(c):
    # A scalloped enamel cap, pointed over the glabella and swept behind
    # the two suns. Both scrolls are chased channels, not painted lines.
    u,v=square(36,6)
    s=2.*u-1.
    a=abs(s)
    x=(129.-44.*v)*s
    lower=98.+20.*np.sin(a*pi)-17.*a*a-10.*np.exp(-(s/.13)**2)
    upper=187.-40.*a*a
    cap=on(x,lower+(upper-lower)*v,4.+4.*np.sin(pi*v))
    c.net(BLUE,cap,.89+.1*(1.-a))
    c.wire(BRASS,cap[0],4.79,.97,n=6)
    c.wire(EDGES,cap[0]+[0.,1.,4.04],.926,.85,n=4)
    c.wire(BRASS,cap[-1],4.44,.88,n=6)
    for sign in (-1.,1.):
        # The scroll's inner arc starts on the cap, while the return
        # circles an open pool of sky beyond the temple.
        orbit=line([[11.,115.,112.],[35.,129.,112.],[84.,138.,94.],
                    [130.,134.,58.],[165.,113.,41.],[181.,84.,35.],
                    [174.,57.,41.],[151.,59.,52.],[145.,78.,58.],
                    [157.,87.,56.],[163.,78.,56.]],36)
        orbit[:,0]*=sign
        r=np.interp(np.linspace(0,1,len(orbit)),[0,.33,.57,.80,1],[3.,9.,11.,7.,3.5])
        c.wire(BRASS,orbit,r,.89,n=7,axis=Z,cap=True)
        c.wire(EDGES,orbit+Z*r[:,None]*.96,np.maximum(1.2,r*.20),.94,n=4)
        c.bead(BLUE,orbit[-1]+Z*2.4,[5.8,5.8,5.9],1.,8,4)
        # A short fan of low relief dawn rays emerges above each arc.
        for j in range(5):
            t=j/4.
            ax=20.+67.*t
            y=130.+5.*np.sin(t*pi)
            bx=24.+59.*t
            end=180.-40.*(bx/85.)**2
            a=np.linspace(0,1,5)
            xx=sign*(ax+(bx-ax)*a)
            yy=y+(end-y)*a
            h=np.array([3.,7.95,7.9,6.49,1.82])
            c.wire(BRASS,on(xx,yy,h),np.array([.6,2.86,3.45,2.7,1.7]),.82,n=5)
    # Clasp cut into the cap in the shape of a long hour hand.
    c.lozenge(BRASS,[0.,152.,91.],[[0.,-64.],[11.,-26.],[19.,12.],[12.,37.],
              [0.,57.],[-12.,37.],[-19.,12.],[-11.,-26.]],
              [[-34.,0.],[-32.,1.],[8.,1.],[15.,.79],[23.,0.]],.92,rotation(x=-19.))
    c.seam(EDGES,[[0.,98.],[0.,126.],[0.,156.],[0.,180.]],1.76,.97,n=5,lift=11.,count=11)
    c.bead(BRASS,[0.,115.,117.],[11.,11.,7.],.87,10,5)
    c.bead(BLUE,[0.,115.,122.],[7.3,7.3,5.],1.,10,5)

def add(r,quick=False):
    """Attach the complete face and return socket offsets relative to M."""
    apply_finish(r,quick)
    c=Carving(r)
    casting(c)
    nose(c)
    eyes(c)
    cheekbones(c)
    tooth=mouth(c)
    headdress(c)
    return {'eyes':(0.,.040,.094),'tooth':tuple(float(x) for x in tooth)}
