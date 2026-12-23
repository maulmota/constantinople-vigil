"""Three open annuli, twelve inset hours and live solar and lunar spindles."""
from workshop import *

def annulus(r,b,m,profile,n=64,shade=1.):
    rad,depth=np.asarray(profile,float).T[...,None]
    t=np.linspace(0,tau,n+1)[None,:]
    uv=np.stack(np.broadcast_arrays(5*t/tau,(rad+depth)*3),-1)
    r.net(m,AXIS+vec(rad*np.sin(t),rad*np.cos(t),depth),b,shade,uv)

def rim(r,k):
    b='circle'+str(k)
    R=RINGS[k]
    w=(.091,.074,.053)[k];h=(.043,.037,.032)[k]
    ri=R-w
    annulus(r,b,'brass' if k!=1 else 'bronze',
            [(ri+.009,-h),(ri,-h+.011),(ri,h-.011),(ri+.009,h),
             (R-.011,h),(R,h-.011),(R,-h+.012),(R-.011,-h),(ri+.009,-h)])
    for d in (1,-1):
        outer=R-.013;inner=ri+.013
        annulus(r,b,['enamel','brass','enamel'][k],
                [(inner,h*d),(inner+.004,(h+.005)*d),(outer-.004,(h+.005)*d),(outer,h*d)][::d])
        if d>0:
            for edge in [inner,outer]:
                r.ring('gold',AXIS+Z*(h+.001),edge,edge,.0055,b,64,5,rotation=rx(90))
    for i in range(48 if k==0 else 24):
        a=tau*i/(48 if k==0 else 24)
        d=spoke(a);t=spoke(a+pi*.5);c=AXIS+d*(R-w*.5)
        top=c+Z*(h+.006)
        if k==0 and i%4==0:
            # Hour niches are backed by open air. Four larger keystones
            # carry lapis, the intervening eight carry little ivory studs.
            ruby=i%12==0
            u=.068 if ruby else .052
            r.plaque('gold',b,top,t,d,
                    [(-u,0),(-.035,-.022),(0,-.039),(.035,-.022),(u,0),(.024,.029),(-.024,.029)],.013)
            r.gem(b,top+.012*Z,Z,.031 if ruby else .021,'glass' if ruby else 'ivory',.49,8)
            s=np.linspace(0,pi,10)
            arch=AXIS+d*(ri+.006)-d*(.075*np.sin(s))[:,None]+t*(.078*np.cos(s))[:,None]
            r.tube('brass',b,arch,.011,.97,6,r2=.02,axis=Z)
            r.bead('pearl',b,AXIS+d*(ri-.067),.013,.9,7,4)
        elif k==0 or (k==1 and i%2==0):
            h1=.023 if not i%2 else .013
            r.plaque('ivory' if i%2==0 else 'gold',b,top,t,d,[(-.007,-h1),(.007,-h1),(.006,h1),(-.006,h1)],.005)
        else:
            r.rivet(b,top,Z,.012 if k==1 else .008,'gold',n=6)
    if k==0:
        # A through pin on the meridian always lands in the foot and crown.
        for s in [-1,1]:
            r.washer('gold',b,AXIS+Y*s*(R-.047),Y,.063,.069,n=14)
    else:
        # Each wheel has its own narrow diametrical crossbar. The spindles
        # meet in the central bearing, even when the wheels turn edge-on.
        for s in [-1,1]:
            a=(0 if k==1 else pi/2)+(pi if s<0 else 0)
            d=spoke(a)
            r.rod('bronze',b,AXIS+d*.044,AXIS+ri*d,(.026,.017),n=8)
            r.washer('gold',b,AXIS+d*(ri-.03),d,.038,.061,n=10)
            r.rivet(b,AXIS+Z*(h+.009)+d*(R-w*.5),Z,.022,'gold',n=8)

def spindle(r,name):
    b=name+'Spindle'
    end=AXIS+Y*ORBIT
    r.rod('iron',b,AXIS,end,(.045,.028),n=10)
    for d in [-1,1]:
        r.tube('gold',b,[AXIS+Y*t+X*d*w for t,w in [(.046,.03),(.132,.048),(.42,.032),(.69,.028)]],
               [.015,.011,.008,.014],1.,6,cap=True)
    for y in [.136,.557,.633]:
        r.washer('brass',b,AXIS+y*Y,Y,.046,.033,n=10)
    r.bead('bronze',b,end,.074,.89,12,7)
    r.rod('gold',name,end-Z*.084,end+Z*.044,.068,n=12)

def solar(r):
    c=AXIS+Y*ORBIT;b='sun'
    r.turn('gold',b,c,Z,[(-.066,.038),(-.051,.124),(-.024,.162),(.007,.17),
           (.032,.159),(.043,.13),(.061,.093),(.071,0.)],28)
    r.turn('sunfire',b,c,Z,[(.028,.149),(.046,.147),(.079,.116),(.101,.062),(.105,0.)],28)
    for d,h,z in [(.166,.007,.017),(.133,.006,.06),(.067,.004,.101)]:
        r.ring('gold',c+Z*z,d,d,h,b,28,5,rotation=rx(90))
    for i in range(16):
        a=tau*i/16;d=spoke(a);t=spoke(a+pi/2)
        v=.244 if i%2==0 else .206
        r.plaque('gold' if i%2 else 'pearl',b,c-Z*.007,t,d,
                 [(-.028,.148),(.023,.148),(.013,v-.031),(0,v),(-.013,v-.031)],.016)
    for i in range(8):
        a=tau*i/8
        r.rivet(b,c+spoke(a)*.112+Z*.078,Z,.01,'pearl',n=6)
    r.gem(b,c+Z*.102,Z,.038,'pearl',.7,10)

def lunar(r):
    c=AXIS+Y*ORBIT;b='moon'
    # True two-arc crescent with a hollow bite, a pallid lip on either side,
    # and a separate rotary shutter for the moment of occultation.
    R=.197;inner=.166;off=.088
    x=(R*R-inner*inner+off*off)/(2*off)
    a=acos(x/R);a2=acos((x-off)/inner)
    h=np.linspace(a,2*pi-a,37);g=np.linspace(a2,2*pi-a2,37)
    out=c+vec(R*np.cos(h),R*np.sin(h),0)
    inside=c+vec(off+inner*np.cos(g),inner*np.sin(g),0)
    for side in [-1,1]:
        p=out+Z*side*.037;q=inside+Z*side*.037
        line=np.stack((p,(p+q)*.5+Z*side*.009,q))
        r.net('enamel',line,b,1.,wrap=False,reverse=side<0)
        r.tube('pearl',b,p,.012,1.,7)
        r.tube('ivory',b,q,.009,1.,6)
    for i,edge in enumerate([out,inside]):
        r.net('gold',np.stack([edge-Z*.037,edge+Z*.037]),b,wrap=False,reverse=bool(i))
    for j in [6,12,18,24,30]:
        p=.5*(out[j]+inside[j])+Z*.046
        r.gem(b,p,Z,.017 if j!=18 else .025,'pearl',.68,7)
    r.turn('shade','occultor',c,Z,[(-.014,0.),(-.013,.163),(-.008,.177),(.009,.177),(.013,.166),(.015,0.)],36)
    r.ring('ivory',c,.177,.177,.005,'occultor',36,5,rotation=rx(90))

def support(r):
    b='armillary'
    r.turn('bronze',b,AXIS,Y,[(-1.33,.124),(-1.187,.133),(-1.134,.085),(-1.081,.067),
                   (-.933,.046),(-.865,.023),(-.213,.023),(-.093,.045)],18)
    r.rod('iron',b,AXIS-.137*Z,AXIS+.077*Z,.082,n=14)
    for s in [-1,1]:r.gem(b,AXIS+.083*s*Z,s*Z,.077,'glass',.78,12)
    for y,rad,width in [(-1.21,.146,.064),(-1.143,.111,.038),(-.971,.064,.042)]:
        r.washer('brass',b,AXIS+Y*y,Y,rad,width,n=16)
    # A common line through two trunnions. The ring turns about this
    # oblique meridian, so it never leaves the cap as it closes edge-on.
    mast=rx(MERIDIAN)@Y
    outward=rx(MERIDIAN)@Z
    base=AXIS-1.116*mast
    r.rod('iron',b,AXIS-1.171*Y,base,.047,n=10)
    r.turn('brass',b,base,mast,[(-.079,.041),(-.056,.077),(.009,.061),(.041,.038)],12)
    r.turn('gold',b,AXIS,mast,[(1.113,.054),(1.153,.078),(1.181,.072),
                 (1.19,.049),(1.209,.047),(1.278,.031),(CROWN,0.)],12)
    r.gem(b,AXIS+mast*1.18+outward*.049,outward,.034,'glass')
    drop=r.pivots['drop']
    # The falling glass is captive between two small gold lips at rest.
    for sign in [-1,1]:
        q=fillet([AXIS+.057*X*sign+.063*Z,AXIS+V(.078*sign,-.061,.16),
            drop+.105*Y+V(.055*sign,0,-.023),drop+V(.014*sign,.048,0)],9)
        r.tube('gold',b,q,.009,1.,6,cap=True)
        r.bead('brass',b,q[-1],.014,n=7,h=5)
    r.turn('focus','drop',drop,Y,[(-.075,0.),(-.053,.03),(-.031,.036),(.017,.023),(.061,0.)],9)
    r.washer('gold','drop',drop-.032*Y,Y,.04,.013,n=10)

def add(r):
    for i in range(3):rim(r,i)
    support(r)
    for name in ['sun','moon']:spindle(r,name)
    solar(r);lunar(r)
