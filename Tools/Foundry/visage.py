"""Poured votive face, furnace vents, ears and openwork sun wheel."""
from casting import *
from bell import GOLD, BRONZE, OX, IRON, EMBER, WHITE
FACE='polished mask'
DARK='soot'

# Mask construction follows negative X = the figure's right side.
# Keep the mouth, nose, and cheeks asymmetric under the broken lower edge.
def lens(x,y,a,b,w,h):
    return np.exp(-((x-a)/w)**2-((y-b)/h)**2)

def sculpt(x,y):
    ax=abs(x)
    brow=.094+.048*saturate((ax-.05)*6)-.037*smooth((ax-.18)/.11)
    mass=.021*lens(x,y,0,.165,.218,.194)
    mass+=.041*lens(ax,y,.115,brow,.113,.036)
    mass-=.027*lens(ax,y,.117,.04,.083,.05)
    mass+=.073*lens(x,y,0,-.015,.037,.122)
    mass+=.075*lens(x,y,0,-.049,.042,.04)
    mass+=.038*lens(ax,y,.039,-.061,.022,.023)
    mass+=.038*lens(ax,y,.164,-.041,.08,.049)
    mass-=.021*lens(ax,y,.156,-.121,.064,.061)
    mass+=.043*lens(x,y,0,-.138,.096,.06)
    mass+=.041*lens(x,y,0,-.2,.087,.045)
    mass-=.008*lens(x,y,0,-.106,.015,.022)
    return mass

def depth(x,y):
    xr,zr,off=shape(y)
    return off+zr*np.sqrt(saturate(1.-(x/np.maximum(.001,xr))**2))+sculpt(x,y)

def shape(y):
    h=np.asarray(y)
    width=.284*np.sqrt(saturate(1.-((h-.035)/.337)**2))
    jaw=smooth((h+.255)/.257)
    width*=.797+.203*jaw
    z=.217*np.sqrt(saturate(1.-((h-.021)/.322)**2))
    off=.026+.049*(1.-jaw)
    return width,z,off

def cheek(x,y,raise_r=0.):
    return MASK+vec(x,y,depth(np.asarray(x),np.asarray(y))+raise_r)

def face(r):
    b='mask'
    u,v=grid(54,33)
    a=(u-.5)*tau
    h=-.258+.594*v
    xr,zr,off=shape(h)
    x=xr*np.sin(a)
    z=off+zr*np.cos(a)
    z+=sculpt(x,h)*smooth(np.cos(a)*2)
    p=MASK+vec(x,h,z)
    shade=.82+.087*np.cos(a*2)-.065*np.sin(3*a+.24)
    shade-=.49*lens(abs(x),h,.119,.048,.084,.048)*smooth(np.cos(a)*3.)
    r.net(FACE,p,b,shade,uv=np.stack([u*1.9,1-v*.82],-1))
    for y,rev in [(.336,False),(-.258,True)]:
        row=p[-1] if y>0 else p[0]
        r.net(IRON,np.stack([row,np.tile(MASK+Y*y,(len(row),1))]),b,reverse=rev)
    # A narrow gilt nose has polished planes and a small hollow at each ala.
    h=np.linspace(-.08,.113,19)
    q=np.linspace(-1.,1.,7)[None,:]
    width=np.interp(h,[-.08,-.062,-.019,.08,.113],[.015,.053,.030,.024,.009])
    x=q*width[:,None]
    yy=h[:,None]+.009*q*q
    nose=cheek(x,yy,.0035+.009*(1.-abs(q)))
    r.net(GOLD,nose,b,.86,wrap=False)
    for s in (-1,1):
        p=cheek(.034*s,-.067,.011)
        r.oval(DARK,p,[.015,.005,.009],b,9,5,.79,rotation=rz(11*s))
    r.sweep(GOLD,cheek(np.zeros_like(h),h,.012),np.linspace(.009,.003,len(h)),b,n=5)

    # Almond-shaped fire ports sit inside enamel recesses. The rim hoods
    # the eye at the upper edge. The brow is an independent chamfered plate.
    for k,s in SIDES:
        w=np.linspace(0.,1.,19)
        t=np.linspace(0.,1.,6)
        ux,uy=np.meshgrid(w,t)
        eye_y=.028+.034*ux+.008*np.sin(pi*ux)
        arch=np.sin(pi*ux)**.79
        x=s*(.049+.155*ux)
        y=eye_y+(.079*uy-.038)*arch
        p=cheek(x,y,.011)
        r.net(DARK,p,b,.57,wrap=False,reverse=s<0)
        xi=s*(.063+.123*ux)
        yi=.033+.0275*ux+.007*np.sin(pi*ux)+(.034*uy-.017)*arch
        r.net(WHITE,cheek(xi,yi,.014+.009*arch*np.sin(pi*uy)),b,wrap=False,reverse=s<0)
        for i,mat in [(0,OX),(-1,GOLD)]:
            r.sweep(mat,p[i]+Z*.002,np.sin(w*pi)*.007+.004,b,n=5)
        # Dark carved lids meeting the winged nose bridge.
        h=.082+.077*w-.025*w*w
        x=s*(.019+.205*w)
        ridge=cheek(x,h,.014)
        r.sweep(BRONZE,ridge,.011+.019*np.sin(w*pi),b,.69,n=7,r2=.022,axis=Y)
        r.sweep(GOLD,ridge+V(0,-.015,.014),.004+.006*np.sin(w*pi),b,n=5)
        # Eye corner drops, joined to the copper mask at both ends.
        q=np.linspace(0,1,12)
        for j in range(2):
            x=s*(.170+.031*j-.051*q+.019*np.sin(pi*q))
            y=.012-.167*q+.024*j
            r.sweep(GOLD if j==0 else OX,cheek(x,y,.004),np.linspace(.007,.004,len(q)),b,n=5)
        # Poured cheek plates, fashioned into a staircase toward the ear.
        p0=cheek(.207*s,.034,.009)
        p1=cheek(.148*s,-.156,.003)
        r.facet(FACE,b,p1,p0,.039,.024,side=X,depth=.022)
        p0=cheek(.214*s,.055,.012)
        p1=cheek(.202*s,-.108,.014)
        r.facet(OX,b,p1,p0,.020,.026,side=X,depth=.019)
        r.stud(GOLD,b,p0,Z,.017,.010,1.,9)

    # Tense closed lips above a chin of seven cast organ reeds. A thin line
    # at the centre catches light when the lower resonator opens to toll.
    x=np.linspace(-1.,1.,26)
    q=.082*x
    y=-.132-.009*x*x+.004*np.cos(2*pi*x)
    for dj,mat,radius in [(.011,BRONZE,.009),(-.006,GOLD,.008),(.002,DARK,.004)]:
        radius1=radius*(1.-x**2)+.0015
        r.sweep(mat,cheek(q,y+dj,.008),radius1,b,n=6)
    r.sweep(EMBER,cheek(q*.75,y+.001,.012),.0007+.0028*(1.-x*x),b,n=5)
    for i in range(-3,4):
        a=i/3
        p0=cheek(.134*a,-.153+.063*a*a,.002)
        p1=MASK+V(.159*a,-.227+.10*a*a,.249-.084*a*a)
        p2=MASK+V(.121*a,-.433+.17*a*a,.243-.073*a*a)
        path=curve([p0,p1,p2],7)
        r.sweep(GOLD if i%3==0 else OX,path,[.014,.028,.033,.030,.024,.016,.004],
                'jaw',.85,n=7,axis=X)
        r.sweep(FACE,path+Z*.017,np.linspace(.009,.003,len(path)),'jaw',.94,n=5)
        if abs(i)>=2:
            edge=path+Z*.018+X*np.sign(i)*np.array([.006,.017,.021,.021,.014,.008,.003])[:,None]
            r.sweep(GOLD,edge,np.linspace(.007,.002,len(edge)),'jaw',.92,n=5)
    # Deliberate fracture crosses only the left temple and cheek.
    path=np.array([[.088,.273],[.086,.219],[.133,.171],[.132,.136],
                   [.176,.11],[.172,.091],[.212,.061],[.209,.008],[.223,-.027]])
    x,y=curve(path,32).T
    r.sweep(DARK,cheek(x,y,.011),.008,b,n=5)
    r.sweep(EMBER,cheek(x,y,.017),.0038,b,n=5)

def crown(r):
    b='mask'
    # Tight hammered cap. A short decorated band follows the brow.
    u,v=grid(32,8)
    z=.225*np.cos(u*tau)
    x=.295*np.sin(u*tau)
    h=.191+.151*v-.027*np.cos(2*tau*u)
    radius=.881+.119*np.sin(.39+v*pi*.84)-.45*v**5
    p=MASK+vec(x*radius,h,.02+z*radius)
    r.net(OX,p,b,.94)
    for row in (0,2,-2):
        r.sweep(GOLD,p[row],.015 if row==0 else .009,b,.96,n=6)
    r.lathe(FACE,[[.307,.164,.143],[.341,.172,.159],[.367,.122,.135],[.38,0,0]],
            b,23,.95,loc=MASK)
    # The pointed key unites the brow with the crown's central bead.
    r.facet(GOLD,b,MASK+V(0,.089,.273),MASK+V(0,.326,.199),.065,.032,side=X)
    r.oval('lapis',MASK+V(0,.216,.273),[.032,.051,.019],b,10,7)
    r.stud(GOLD,b,MASK+V(0,.26,.259),Z,.012,.007)
    for k,s in SIDES:
        ear=MASK+V(.273*s,.006,0)
        r.oval(IRON,ear,[.067,.117,.106],b,14,8,.83)
        r.ring(GOLD,ear+V(.044*s,.004,0),.079,.074,.012,b,19,6,rotation=rz(90))
        r.stud(GOLD,b,ear+V(.058*s,0,0),X*s,.049,.023)
        # Each hanging earring is a small kiln key suspended from a bronze
        # loop. They lag behind the turn of the mask, independently.
        key='ear'+k
        h=MASK+V(.315*s,-.104,.035)
        r.ring(GOLD,h,.045,.066,.012,key,16,6,rotation=rx(90))
        r.facet(OX,key,h-Y*.271,h-Y*.041,.057,.037,side=X)
        r.sweep(GOLD,[h-Y*.052,h-Y*.112+Z*.044,h-Y*.237+Z*.013],.009,key,n=5)
        r.stud(GOLD,key,h-Y*.129+Z*.031,Z,.023,.011,n=8)

def nimbus(r):
    b='nimbus'
    c=MASK+V(0,0,-.182)
    # Twin chased hoops and a thin red cord frame the cutout rays. Larger
    # oblique flames alternate with the small gold points. Gaps show sky.
    for rad,width,shift,mat in [(.405,.029,-.03,BRONZE),(.42,.013,.003,GOLD),
                                  (.496,.021,-.016,OX),(.51,.011,.004,GOLD),
                                  (.528,.007,.003,EMBER)]:
        r.ring(mat,c+Z*shift,rad,rad,width,b,46,6,rotation=rx(90))
    for i in range(-8,9):
        a=i*pi/12
        d=V(sin(a),cos(a),0)
        tangent=V(cos(a),-sin(a),0)
        # Long central ray ends exactly at 4.12 m in neutral bind.
        length=.765 if i==0 else .685+.028*cos(3*a) if i%2==0 else .60
        tip=c+d*length+Z*.011
        base=c+d*.481
        r.facet(GOLD,b,base,tip,.047 if i%2==0 else .034,.028,side=tangent,depth=.022)
        if i%2==0:
            for s in (-1,1):
                side=base+d*.036+s*tangent*.046
                end=tip-d*.071+s*tangent*.04
                r.facet('copper',b,side,end,.018,.018,side=tangent,depth=.016)
        r.facet(BRONZE,b,c+d*.399,c+d*.499,.034,.026,side=tangent,depth=.026)
        r.stud('lapis' if i%2 else GOLD,b,c+d*.452+Z*.023,Z,.019,.013)
    for s in (-1,1):
        # Suspended return braces locate the halo behind the temples.
        a=V(s*.27,-.23,.04)
        r.sweep(BRONZE,[c+a,c+V(.325*s,-.262,0),c+V(.395*s,-.324,0)],.026,b,n=7)
    # Concentric reverse boss is visible in the back view.
    r.oval(OX,c-Z*.055,[.298,.295,.074],b,22,13,.76)
    r.ring(GOLD,c-Z*.088,.284,.274,.015,b,30,6,rotation=rx(90))
    r.stud(FACE,b,c-Z*.11,-Z,.192,.041,.9,17)
    for i in range(8):
        a=i*pi*.25
        d=V(sin(a),cos(a),0)
        r.facet(GOLD,b,c+d*.063-Z*.156,c+d*.197-Z*.138,.026,.016,
                side=V(-cos(a),sin(a),0),depth=.008)

def make(r):
    face(r)
    crown(r)
    nimbus(r)
