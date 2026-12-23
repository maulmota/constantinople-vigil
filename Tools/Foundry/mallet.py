"""A hand-wrought external clapper, including the supporting fist."""
from casting import *
from bell import BRONZE,GOLD,OX,IRON,EMBER,WHITE
from apparatus import MIRROR,RED,GUN

def hammer(r):
    b='handR'
    g=r.pivots[b]
    # A straight through-shaft with a raised stop on each side of the four
    # fingers. It shares the gripping hand's frame at all times.
    r.lathe(IRON,[[-.413,.058],[-.268,.064],[-.191,.05],[.207,.05],[.301,.066],
                 [.557,.055],[.981,.048],[1.236,.071],[1.435,.069],[1.593,.081]],b,18,loc=g)
    r.lathe(RED,[[-.196,.05],[-.188,.057],[.195,.057],[.210,.048]],b,18,.64,loc=g)
    t=np.linspace(0,1,75)
    q=g+polar(t*14*pi)*.057+vec(0,-.187+.376*t,0)
    r.sweep(MIRROR,q,.0034,b,.81,n=5)
    # Heavy balanced pommel with an opposing six-ribbed pear.
    r.lathe(MIRROR,[[-.456,0],[-.455,.024],[-.444,.054],[-.420,.084],[-.373,.104],
                      [-.331,.096],[-.299,.072],[-.277,.065],[-.245,.047]],b,20,.94,loc=g)
    for i in range(8):
        a=tau*i/8
        v=polar(a)
        tangent=np.cross(Y,v)
        r.facet(OX,b,g-Y*.434+v*.079,g-Y*.296+v*.078,.025,.035,
                side=tangent,depth=.025)
    # Rounded sockets mount the decorated shaft and the bell-shaped throat.
    for h,w,rad,m in [(-.286,.04,.089,GOLD),(-.227,.043,.083,OX),(-.195,.025,.072,GOLD),
                      (.207,.03,.079,GOLD),(.264,.068,.084,OX),(.323,.028,.081,GOLD),
                      (.435,.025,.071,GOLD),(.985,.025,.062,RED),(1.114,.034,.083,GOLD),
                      (1.206,.075,.109,OX),(1.268,.026,.105,GOLD)]:
        r.collar(m,b,g+h*Y,Y,rad,w,n=16)
    for i in range(5):
        a=tau*i/5
        u=np.linspace(0,1,20)
        dir=polar(a+u*1.51)
        p=g+dir*(.071-.013*np.sin(pi*u))[:,None]+vec(0,.314+u*.826,0)
        r.sweep(GOLD if i%2==0 else OX,p,.008+.004*np.sin(pi*u),b,.85,n=6)
    r.lathe(BRONZE,[[1.164,.085],[1.241,.108],[1.317,.103],[1.397,.131],[1.451,.171],
                    [1.501,.184],[1.559,.174],[1.616,.158]],b,22,loc=g)
    for i in range(10):
        a=i*tau/10
        v=polar(a)
        tangent=np.cross(Y,v)
        r.facet(GOLD,b,g+Y*1.267+v*.105,g+Y*1.524+v*.188,.026,.027,side=tangent)
    for h,rad,m in [(1.399,.134,MIRROR),(1.475,.184,OX),(1.513,.191,GOLD)]:
        r.ring(m,g+Y*h,rad,rad,.014,b,22,6)

def bulb(r):
    b='mallet_head'
    c=r.pivots[b]
    # Preserve a solid sphere at the tip, either flank and underneath the
    # raised impact ring. Weathering and chased ribs sit within its bound.
    def dome(a,h,rad):
        radial=np.cos(h)*rad
        return c+vec(np.sin(a)*radial,np.sin(h)*rad,np.cos(a)*radial)
    u,v=grid(64,28)
    a=u*tau
    h=(v-.5)*pi
    wear=(.007+.007*np.cos(a*12)**2)*np.sin(h*2.)**2
    body=BULB-wear-.0035*np.cos(h)**2
    shade=.828+.107*np.sin(a*12+.18)*np.cos(h)+.046*np.cos(a*3)
    r.net(BRONZE,dome(a,h,body),b,shade,uv=np.stack([u*1.8,1-v*.955],-1))
    for h0,h1,mat in [(-.30,-.262,GOLD),(-.25,-.067,OX),(-.063,.063,MIRROR),
                     (.068,.172,GUN),(.175,.221,EMBER),(.229,.291,GOLD),
                     (.763,.819,OX),(.83,.854,GOLD),(1.189,1.24,GOLD)]:
        u,v=grid(52,3)
        r.net(mat,dome(tau*u,h0+(h1-h0)*v,BULB),b,.98)
    # Raised tongues at opposite ends of the shoulder. The ribs converge to
    # an annular seal at the poll. Four long dark facets break the repetition.
    for i in range(12):
        a0=i*tau/12
        for s in (-1,1):
            u,v=grid(4,7)
            h=(.288+(.491 if s>0 else .692)*v)*s
            a=a0+(u-.5)*.263*(1.-v**1.56)
            dist=BULB-.0025*(2*u-1)**2
            mat=GOLD if i%3 else OX
            r.net(mat,dome(a,h,dist),b,.94,wrap=False,reverse=s<0)
        # Inset sunburst in the distal pole. This is the part presented
        # outward during the upright warning, before the head descends.
        u,v=grid(3,6)
        h=.862+(.676 if i%2==0 else .381)*v
        a=a0+(u-.5)*.344*(1.-v*.75)
        r.net(GOLD,dome(a,h,.3149),b,.93,wrap=False)
    r.ring(EMBER,c-Y*.274,.135,.135,.008,b,21,5)

def fist(r):
    b='handR'
    c=GRIP_R
    r.oval(IRON,c+V(-.014,0,-.112),[.146,.197,.070],b,18,11,.91)
    r.oval(OX,c+V(.011,.002,-.154),[.139,.16,.049],b,15,8,.76)
    r.stud(GOLD,b,c-Z*.185,-Z,.097,.031,n=16)
    r.stud('lapis',b,c-Z*.214,-Z,.061,.022,n=11)
    # Four separate curved fingers. Each pad follows the cylindrical leather
    # wrap. Leave a narrow dark seam between adjacent cast phalanges.
    for i in range(4):
        y=-.12+.080*i
        r0=.039 if i in (1,2) else .0365
        points=curve([[-.062,y-.006,-.101],[-.111,y,-.065],
                      [-.097,y,.016],[-.066,y+.006,.074],[.016,y+.011,.097],
                      [.072,y+.015,.066],[.093,y+.013,.012]],20)
        radii=np.interp(np.linspace(0,1,len(points)),[0,.18,.49,.82,1],
                        [r0*1.22,r0*1.17,r0,r0*.97,r0*.82])
        r.sweep(BRONZE,c+points,radii,b,.925,n=9,r2=radii*1.1,axis=Y,cap=True)
        for j in (3,9,15):
            normal=unit(points[j]*V(1,0,1))
            r.oval(IRON,c+points[j],V(.043,r0,.044),b,10,6,.84)
            r.stud(GOLD,b,c+points[j]+normal*.034,normal,.028,.015,n=8)
        for start,stop in [(4,9),(10,15),(15,20)]:
            ridges=points[start:stop]
            line=c+ridges+unit(ridges*V(1,0,1))*.033
            r.sweep(GOLD if start!=10 else MIRROR,line,.012,b,n=6,r2=.016,axis=Y)
    # Opposing thumb reaches across the first two fingers, locking the grip
    # in place when the pendulum changes direction.
    thumb=curve([[.063,.078,-.117],[.129,.118,-.076],[.148,.133,-.011],
                 [.146,.119,.068],[.103,.091,.114],[.064,.061,.132]],17)
    r.sweep(BRONZE,c+thumb,np.linspace(.061,.037,len(thumb)),b,n=10,axis=Y,cap=True)
    line=c+thumb+unit(thumb*V(1,0,1))*np.linspace(.049,.033,len(thumb))[:,None]
    r.sweep(GOLD,line,.013,b,n=6)
    for j in (4,10,15):
        normal=unit(thumb[j]*V(1,0,1))
        r.stud(MIRROR,b,line[j],normal,.039,.022,n=8)

def make(r):
    hammer(r)
    bulb(r)
    fist(r)
