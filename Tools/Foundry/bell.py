"""A hanging city bell. The sounding lip, waist, shoulder, crown and bore are one casting."""
from casting import *

BRONZE='bell metal'
GOLD='raised gilding'
OX='verdigris'
IRON='kiln iron'
EMBER='smouldering'
WHITE='live coals'

# Axial profile of the sound bow. The maximum is the gameplay hit radius.
WIDTH=np.array([[1.247,1.059],[1.259,1.092],[1.282,1.099],[1.300,1.100],[1.335,1.095],
                [1.365,1.071],[1.39,1.022],[1.442,.964],[1.521,.894],[1.608,.831],
                [1.701,.777],[1.771,.748],[1.854,.717],[1.958,.688],[2.072,.663],
                [2.188,.646],[2.28,.638],[2.358,.626],[2.437,.612],[2.496,.606],
                [2.556,.585],[2.61,.551],[2.667,.491],[2.701,.414],
                [2.728,.321],[2.747,.192]])
def radius(y):
    return np.interp(y,*WIDTH.T)

def fracture(y):
    # A missing wedge of bronze at the lower edge. A thin cooling crack
    # branches from it on the shoulder. Both sides have real wall thickness.
    h=np.asarray(y)
    center=.477+.060*np.sin(17*h+.4)+.024*np.sin(46*h)
    width=np.interp(h,[1.247,1.39,1.442,1.608,1.70,1.88,2.072,2.28,2.51,2.74],
                      [.187,.159,.184,.083,.126,.060,.043,.016,.003,0.])
    return center+width,center-width+tau

def point(y,a,raise_r=0.):
    return polar(a)*(np.asarray(radius(y)+raise_r)[...,None])+vec(0,y,0)

def profile(y,shift=0.,n=96):
    y=np.asarray(y)[:,None]
    first,end=fracture(y)
    a=mix(first,end,np.linspace(0,1,n+1)[None,:])
    depth=np.broadcast_to(shift,(len(y),))[:,None]
    return point(y,a,depth),a

def contour(r,m,levels,deltas,shade=1.,n=88,b='bell'):
    y=np.asarray(levels)[:,None]
    p,a=profile(levels,deltas,n)
    uv=np.stack(np.broadcast_arrays(a*4/tau,1-y),axis=-1)
    r.net(m,p,b,shade,uv,wrap=False)
    # Thin end plates ensure a dark fracture even on the raised decorative rails.
    if len(y)>2:
        for col,flip in [(0,True),(-1,False)]:
            q=p[:,col]
            s=q-polar(a[:,col])*.032
            r.net('copper',np.stack([s,q],axis=1),b,.73,reverse=flip,wrap=False)

def chase(r,m,h,width,depth,shade=1.,n=78):
    w=width*.5
    contour(r,m,[h-w,h-w*.54,h+w*.54,h+w],[-.003,depth,depth,-.002],shade,n)

def shell(r):
    h=WIDTH[:,0]
    p,a=profile(h,0.)
    u=a*4/tau
    v=np.broadcast_to(1-h[:,None],u.shape)
    # Smooth patina follows the old bell form. Darkening inside the broken
    # edge makes the incandescent cavity legible against a bright nave floor.
    erosion=.18*np.exp(-np.minimum(a-a[:,0:1],a[:,-1:]-a)*8.)
    soot=.75+.12*np.cos(a*3-.14)+.048*np.sin(a*12+v*1.7)+.038*np.sin(a*5-v*7)
    col=(soot-erosion)[...,None]*(1.-(.19+.17*np.sin(a*9+v))[...,None]*[.56,.08,0])
    r.net(BRONZE,p,'bell',col,np.stack([u,v],-1),wrap=False)
    thickness=np.interp(h,[1.247,1.45,1.65,2.52,2.747],[.121,.118,.075,.055,.042])
    q,_=profile(h,-thickness)
    inner=np.clip(.36+.42*np.exp(-(a-.6)**2/.23)+.14*np.cos(a*7),.20,.77)
    r.net('copper',q,'bell',inner,np.stack([u,v],-1),reverse=True,wrap=False)
    # Give the actual lip an underside, chamfered toward the cavity.
    edges=np.stack([p[0],mix(p[0],q[0],.68)-Y*.009,q[0]])
    r.net('polished mask',edges,'bell',.87,reverse=True,wrap=False)
    for i,flip in [(0,True),(-1,False)]:
        front=p[:,i]
        back=q[:,i]
        side=1 if i==0 else -1
        tangent=np.cross(Y,polar(a[:,i]))
        rough=.009*np.sin(h*24.6)+.004*np.sin(h*79.)
        mid=mix(front,back,.542)+tangent*(rough*side)[:,None]
        r.net('copper',np.stack([front,mid,back],axis=1),'bell',.97,reverse=flip,wrap=False)
        r.sweep(EMBER,mid[:-3],np.linspace(.011,.003,len(mid)-3),'bell',n=5)
        r.sweep(GOLD,front[:-6],np.linspace(.009,.003,len(front)-6),'bell',.73,n=5)

    # The rounded foot flashes against moving light. Two dark channels and
    # central bright stripe keep the hittable part readable even at 150 px.
    chase(r,GOLD,1.282,.023,.005,1.,88)
    chase(r,IRON,1.342,.041,.006,.82,88)
    chase(r,EMBER,1.341,.011,.010,1.,88)
    chase(r,GOLD,1.367,.021,.010)
    chase(r,OX,1.484,.053,.009)
    chase(r,GOLD,1.462,.013,.014)
    chase(r,GOLD,1.509,.016,.014)
    chase(r,GOLD,2.275,.033,.018)
    chase(r,OX,2.387,.174,.010,.84)
    chase(r,GOLD,2.492,.049,.021)
    chase(r,GOLD,2.537,.015,.009)
    # Interrupted gold chevrons on the broad band, with a worn copper line.
    for i in range(28):
        a=(i-.32)*tau/28
        if .28<a<.73:continue
        j=np.array([-1.,0.,1.])
        levels=1.486+.017*j
        stripe=a+.028*(1.-abs(j))
        p1=point(levels,stripe,.012)
        p2=point(levels,stripe+.094,.012)
        r.net('polished mask',np.stack([p1,p2],axis=1),'bell',.98,wrap=False)
    # Split roof ribs and the cast canon supporting the weight of the shell.
    for i in range(10):
        a=tau*i/10
        yy=np.linspace(2.545,2.745,9)
        r.sweep('polished mask',point(yy,a+.034*np.sin((yy-2.545)*pi/.2),.006),
                np.linspace(.023,.041,len(yy)),'bell',.76,n=6)
    r.lathe(OX,[[2.722,.242],[2.754,.275],[2.788,.223],[2.808,.180],[2.812,0]],'bell',32)
    r.ring(GOLD,[0,2.758,0],.258,.258,.012,'bell',24,5)
    r.ring(IRON,[0,2.84,0],.131,.126,.043,'bell',24,8,rotation=rx(90))

def arcade(r):
    # An arcade of shallow relief. Every bay has a crown with a central
    # keystone and paired palm leaf capitals. Leave space for the defect.
    count=13
    for i in range(count):
        mid=tau*i/count
        if i==1:continue
        da=.205
        u=np.linspace(-1,1,11)
        h=1.988+.19*np.sqrt(np.maximum(0.,1-u*u))
        rise=np.array([1.55,1.66,1.78,1.888])
        arch=np.r_[rise,h,rise[::-1]]
        yaw=mid+da*np.r_[np.full(4,-1),u,np.full(4,1)]
        line=point(arch,yaw,.003)
        # Dark recessed edge and one reflected border.
        r.sweep(OX,line,.028,'bell',.74,n=6)
        r.sweep('polished mask',point(arch,yaw,.024),.011,'bell',.94,n=5)
        toward=polar(mid)
        tangent=np.cross(Y,toward)
        r.facet(GOLD,'bell',point(2.138,mid,.033),point(2.25,mid,.02),.049,.018,
                side=tangent,depth=.03,shade=.96)
        r.stud(GOLD,'bell',point(1.991,mid+da,.024),polar(mid+da),.032,.023,n=7)
        # Cast scallops respond to the moving specular rim. Not a flat decal.
        for side in (-1,1):
            strip=np.linspace(.02,1,8)
            h=1.651+.367*strip
            yaw=mid+side*(.025+.074*np.sin(.92*pi*strip))
            r.sweep(OX,point(h,yaw,.009),np.sin(pi*strip)*.020+.004,'bell',.86,n=5)
        r.facet('polished mask','bell',point(1.688,mid,.021),point(2.074,mid,.027),.027,.018,
                side=tangent,depth=.022,shade=.77)
    # A laurel collar around the shoulder creates a recognizable gold-green
    # belt distinct from the lower striking surface.
    for i in range(48):
        a=(i+.23)*tau/48
        if abs(.477-a)<.046:continue
        for s in (-1,1):
            v=point(2.38,a,.022)
            u=point(2.38+s*.071,a+.125,.022)
            r.facet(GOLD if i%7 else 'polished mask','bell',v,u,.024,.014,
                    side=np.cross(Y,polar(a))*s,depth=.013,shade=.94 if s==1 else .81,swell=.52)
    chase(r,'polished mask',2.38,.014,.024,.9,60)

def fissures(r):
    # Branching heat lines stop well before the intact striking panel.
    for pts in [
       [(.598,1.69),(.76,1.749),(.804,1.842),(.91,1.874),(.925,1.933),(1.175,2.033),(1.30,2.04)],
       [(.361,1.45),(.215,1.558),(.168,1.585),(.094,1.698),(.098,1.747),(-.025,1.859)],
       [(.51,2.04),(.396,2.18),(.262,2.23),(.159,2.418),(.102,2.506),(-.163,2.536)],
       [(.937,1.932),(.989,1.88),(1.25,1.823),(1.326,1.726)],
       [(2.954,1.247),(2.815,1.365),(2.98,1.45),(3.026,1.642),(2.952,1.738),(2.943,1.808)],
       [(2.991,1.592),(3.226,1.702),(3.528,1.781),(3.603,1.714)]
    ]:
        q=np.array(pts)
        # Anchor the cooling lines to the actual opening at that height.
        if q[0,0]<.8:
            start,end=fracture(q[0,1])
            q[0,0]=start+.007 if q[1,0]>.477 else end-tau-.007
        # Follow the wall's actual curvature, even on the flared section.
        t=np.arange(len(q))
        u=np.linspace(0,len(q)-1,3*len(q)-2)
        a,h=[np.interp(u,t,c) for c in q.T]
        # Two nested ribbons wrap the actual cast. Tubes would read as
        # lengths of black wire floating across the hole in the bronze.
        length=np.linspace(0.,1.,len(a))
        width=.014*(1.-length)**.8+.001
        dh,da=np.gradient(h),np.gradient(a)
        scale=np.maximum(np.hypot(dh,da*radius(h)),.001)
        for mat,w,offset in [('soot',width,.005),(EMBER,width*.45,.0075)]:
            dx=dh/scale*w/radius(h)
            dy=-da*radius(h)/scale*w
            edges=np.stack([point(h-dy,a-dx,offset),point(h+dy,a+dx,offset)],axis=1)
            r.net(mat,edges,'bell',wrap=False)
    # Bright metal visible in the aperture, behind the fractured edges.
    # The tongue oscillates separately from the live fire.
    r.lathe('soot',[[1.625,.185],[1.704,.384],[2.19,.406],[2.43,.343],[2.61,.31],[2.637,.13]],'fire',24)
    r.lathe(EMBER,[[1.631,.21],[1.728,.437],[1.956,.447],[2.167,.423],[2.438,.352]],'fire',27)
    for a in np.linspace(-.33,1.28,11):
        p=polar(a)
        side=np.cross(Y,p)
        h=1.493+.13*sin(7*a+.41)
        start=p*.47+Y*h
        end=p*.446+Y*(2.04+.19*cos(15*a))+side*.021
        r.facet(WHITE if a>.1 and a<.9 else EMBER,'fire',start,end,.049,.022,
                side=side,depth=.017,shade=1.)
        r.facet(EMBER,'fire',start+.015*Y-p*.08,end+.07*Y,.12,.044,side=side)
    r.lathe(IRON,[[1.117,.049],[1.188,.073],[1.466,.085],[1.612,.09],
                 [1.748,.13],[2.12,.067],[2.43,.04]],'pendulum',14)
    r.oval('polished mask',[0,1.172,0],[.166,.157,.166],'pendulum',18,12)
    r.ring(EMBER,[0,1.144,0],.166,.166,.019,'pendulum',18,6)
    r.stud(WHITE,'pendulum',[0,1.04,.025],-Y,.054,.02)
    r.collar(GOLD,'pendulum',V(0,1.34,0),Y,.102,.045)

def make(r):
    shell(r)
    arcade(r)
    fissures(r)
