"""The empty robe, mechanical breast, calendar drum and paired catches."""
from workshop import *

def case(r):
    b='underframe'
    # Terraced waist below the teeth. Leave a gap behind the tooth roots.
    r.lathe('bronze',[(.871,.512),(.89,.761),(.914,.886),(.936,.907),(.951,.881),
                     (1.117,.862),(1.158,.906),(1.198,.877),(1.245,.815),(1.318,.726),
                     (1.387,.641),(1.473,.562),(1.522,.547)],b,40,uvscale=(4,2))
    for y,a,c in [(.918,.90,.014),(1.139,.902,.021),(1.212,.863,.013),(1.32,.732,.022)]:
        r.ring('gold' if y<1.22 else 'brass',[0,y,0],a,a,c,b,40,6)
    # A fluted field with open arches of raised gilt wire, dark between piers.
    for i in range(20):
        t=(i+.5)*tau/20
        u,v=grid(6,5)
        a=t+.266*(u-.5)
        l=.07+.070*(np.sin(pi*u)**.68)
        y=1.159+l*v
        rad=.916-.922*l*v+.006*np.sin(pi*u)
        p=vec(rad*np.sin(a),y,rad*np.cos(a))
        r.net('enamel' if i%2 else 'brass',p,b,.89,uv=np.stack((u*.38,1.-v*.31),-1),wrap=False)
        r.tube('gold',b,np.vstack([p[:,0,:],p[-1,1:],p[-2::-1,-1]]),.0068,.94,5)
        if not i%2:r.rivet(b,p[2,3],radius(t)+Y,.015,'gold',n=7)
    # Concentric core can be glimpsed between the turning teeth.
    r.lathe('iron',[(1.311,.614),(1.334,.676),(1.48,.676),(1.497,.603)],b,36)
    r.lathe('gold',[(1.49,.594),(1.507,.671),(1.539,.658),(1.544,.6)],b,36)
    b='ratchet'
    r.lathe('brass',[(1.347,.638),(1.354,.799),(1.368,.856),(1.463,.856),(1.482,.818),(1.487,.638)],b,36)
    r.lathe('iron',[(1.384,.858),(1.452,.858)],b,36)
    for i in range(12):
        t=tau*i/12;d=radius(t);side=radius(t+pi/2)
        at=RATCHET+.829*d-Y*.062
        polygon=[(-.166,-.047),(.153,-.047),(.165,.062),(.084,.144),(-.061,.144),(-.127,.042)]
        r.plaque('brass',b,at,side,-d,[(x,-z) for x,z in polygon],.124)
        front=at+.144*d+.062*Y
        r.plaque('bronze',b,front,side,Y,[(-.046,-.031),(.074,-.031),(.074,.031),(-.046,.031)],.003)
        r.rivet(b,front+.013*side+.002*d,d,.017,'gold',n=6)
        # The twelve stations can still be counted when seen from above.
        r.rivet(b,at+d*.008+.124*Y,Y,.028,'enamel',n=8)
    # The event anchor is a physical fixed point. The rocker moves over it.
    b='underframe'
    r.rod('iron',b,TOOTH-Z*.108,TOOTH,.038,n=10)
    r.rivet(b,TOOTH-Z*.002,Z,.029,'ivory')
    b='escapement'
    r.turn('iron',b,ALTAR,Z,[(-.246,.047),(-.019,.084),(.099,.079),(.143,.046),(.143,0)],14)
    r.gem(b,ALTAR+Z*.143,Z,.055,'glass')
    for s in [-1,1]:
        o=ALTAR+Z*.115
        path=fillet([o,o+V(s*.102,.019,.017),o+V(s*.201,-.024,.022),
                    o+V(s*.235,-.091,.006),o+V(s*.252,-.132,-.037)],10)
        r.tube('brass',b,path,.027,1.,8,axis=Z,r2=.041,cap=True)
        r.tube('gold',b,path+.027*Z,.007,.98,5)
        paw=path[-2]+Z*.023
        r.plaque('ivory',b,paw,X,Y,[(s*-.041,.029),(s*.064,.021),(s*.045,-.1)],.028)
    arm=ALTAR+Z*.095
    r.tube('gold',b,[arm,arm+V(.154,.109,-.073),arm+V(.331,.12,-.158),
                    arm+V(.486,.116,-.2)],[.021,.014,.018,.023],1.,8,cap=True)

def frame_arch(r):
    b='thorax'
    r.lathe('bronze',[(1.473,.541,.54),(1.548,.62,.621),(1.623,.631,.59),
          (1.769,.52,.513),(1.858,.407,.41),(1.886,.33,.33)],b,32,uvscale=(3,2))
    for s in [-1,1]:
        # No solid breast up to the skull. A fork passes behind the opening
        # and the forward leaves frame a view through to the space beyond.
        p=fillet([[s*.283,1.5,.27],[s*.438,1.712,.232],[s*.62,1.902,.112],
                  [s*.677,2.10,-.041],[s*.494,2.23,-.126],[s*.26,2.24,-.174],[0,2.07,-.131]],17)
        r.tube('bronze',b,p,.092,1.,12,r2=.117,axis=Z)
        r.tube('gold',b,p+Z*.086,.014,.89,6)
        r.tube('enamel',b,p-Z*.087,.017,.97,7,r2=.054,axis=Z)
        # The shoulder seat is load bearing even when the elbows rise.
        r.rod('iron',b,shoulder(s)-X*s*.212,shoulder(s)+X*s*.034,.148,n=16)
        a=V(s*.24,1.578,.45)
        q=fillet([a,V(s*.343,1.943,.469),V(s*.42,2.156,.327),V(s*.249,2.296,.276),
                  V(s*.114,2.334,.302)],14)
        r.tube('brass',b,q,[.097-i*.004 for i in range(14)],1.,10,axis=X,r2=.056,cap=True)
        r.tube('gold',b,q+.052*Z,.013,.96,6)
        r.tube('enamel',b,q+.046*Z+X*s*.024,.009,.95,6,r2=.012,axis=Z)
        for i in [4,8,11]:
            r.rivet(b,q[i]+Z*.055,Z,.019,'ivory')
        # Arcades held between the rear support and the cheek trunnions.
        for j in range(3):
            q=fillet([[s*(.40+.04*j),1.611,.164-.17*j],[s*(.49+.08*j),1.822,.14-.197*j],
                      [s*(.531+.06*j),2.,.106-.169*j],[s*(.548+.048*j),2.135,-.098]],9)
            r.tube('brass' if j!=1 else 'enamel',b,q,.03,1.,8,r2=.046,axis=X,cap=True)
    # Hollow rear spine and the fluted support column. The gimbal rotates on
    # this stem, leaving the two drive handles attached to the shoulder fork.
    r.turn('iron',b,CAGE,Y,[(-.04,.136),(.089,.173),(.148,.122),(.462,.097),(.546,.118)],18)
    for i in range(8):
        q=radius(i*pi/4)*.107+CAGE
        r.rod('brass',b,q+.091*Y,q+.488*Y,.019,.93,7)
    for s in [-1,1]:
        d=fillet([[s*.11,1.50,-.44],[s*.305,1.723,-.435],[s*.27,1.973,-.34],[s*.071,2.185,-.15]],12)
        r.tube('gold',b,d,.021,1.,7,r2=.052,axis=Z,cap=True)

def dayplate(r):
    b='thorax'
    r.turn('bronze',b,CHEST,Z,[(-.25,.332),(-.14,.339),(-.072,.32),(-.04,.308),
             (-.021,.293),(-.014,.257),(-.008,.183),(-.008,0.)],28,1.)
    r.turn('enamel',b,CHEST,Z,[(-.047,.291),(-.012,.265),(.02,.238),(.036,.19),(.04,.08),(.04,0.)],28)
    for rad,z in [(.308,-.042),(.271,-.009),(.238,.020)]:
        r.ring('gold',CHEST+Z*z,rad,rad,.011,b,32,6,rotation=rx(90))
    # Eight pierced ivory petals on each shutter echo the nave roundels.
    for j in range(3):
        k='star'+str(j)
        c=r.pivots[k]
        r.turn('iron',k,c,Z,[(-.019,.007),(-.018,.055),(-.009,.066),(.006,.067),(.015,.058),(.015,0)],14)
        r.ring('brass',c+.01*Z,.064,.064,.005,k,16,5,rotation=rx(90))
        for n in range(8):
            a=n*tau/8
            d=spoke(a);t=spoke(a+pi/2)
            petal=[(0,.013),(.011,.0265),(.009,.035),(0,.055),(-.009,.035),(-.011,.0265)]
            r.plaque('pearl',k,c+.015*Z,t,d,petal,.005)
        r.ring('pearl',c+.021*Z,.018,.018,.004,k,12,5,rotation=rx(90))
        r.rod('brass',b,c-.081*Y-Z*.035,c+.08*Y-Z*.035,.012,n=7)
    # A hinged leaf below the three stars seats on a gilt pectoral.
    r.plaque('gold',b,CHEST+Z*.019,X,Y,[(-.076,-.081),(0,-.05),(.076,-.081),(0,-.224)],.021)
    r.gem(b,CHEST+Z*.044-Y*.12,Z,.044,'glass',.63,9)
    # Gilt mouth of the clepsydra. At totality the drop comes to rest here.
    cup=RECEIVER-.041*Y
    r.rod('brass',b,cup-.159*Z-.04*Y,cup-.031*Z-.019*Y,.023,n=9)
    r.turn('gold',b,cup,Y,[(-.045,.017),(-.025,.04),(-.012,.05),
           (0,.056),(.009,.054),(.009,.046),(-.015,.037),(-.042,.016)],13)
    for j in range(4):
        b='aperture'+str(j)
        p=r.pivots[b]
        r.turn('brass',b,p,Z,[(-.209,.041),(-.072,.065),(.032,.054),(.083,.069),(.116,.079),(.127,.069),(.127,.031)],12)
        r.turn('iron',b,p,Z,[(.108,.055),(.124,.051),(.124,.0)],12)
        r.turn('glass',b,p,Z,[(.118,.043),(.126,.038),(.129,.0)],10)

def cranium(r):
    b='mask'
    c=MASK
    # Deep rear bowl and oval socket. The specialist supplies the facial
    # relief, eyelights, enamel and the escaped tooth caught in the mouth.
    r.lathe('bronze',[(-.282,.028,.041),(-.255,.077,.091),(-.184,.135,.165),(-.094,.159,.193),
            (-.041,.151,.189),(-.018,.137,.165),(-.006,.121,.153),(-.006,.0,.0)],b,28,1.,c,rx(90))
    for z,x,y in [(-.079,.16,.196),(-.034,.149,.183)]:
        r.ring('gold',c+Z*z,x,y,.008,b,28,6,rotation=rx(90))
    for s in [-1,1]:
        n=X*s
        r.turn('brass',b,c-.081*Z,n,[(.127,.049),(.141,.08),(.169,.085),(.178,.077),(.181,.024)],14)
        r.gem(b,c-.081*Z+n*.18,n,.054,'glass',.57,10)
        # Each hanging drop is fixed to the lit cap, not to the sky wheel.
        arc=fillet([c-.081*Z+n*.169,c+n*.18+V(0,-.079,-.067),
                    c+n*.143+V(0,-.155,-.069),c+n*.12+V(0,-.19,-.069)],8)
        r.tube('gold',b,arc,.009,1.,6)
        r.bead('glass',b,arc[-1],[.018,.031,.018],1.,9,5)
    r.turn('iron','throat',THROAT,Y,[(-.048,.055),(.012,.069),(.082,.066)],16)
    r.washer('gold','throat',THROAT-Y*.021,Y,.078,.026,n=16)
    # A pair of captive links folds over the left collar. The mask can
    # withdraw from the closing hoops without leaving its throat behind.
    anchor=SHAFT
    r.tube('bronze','armillary',[V(0,2.247,0),V(.246,2.247,.116),anchor],
           [.055,.061,.046],1.,10,cap=True)
    mount,elbow,end=slide()
    for name,a,z,depth in [('neckA',mount,elbow,-.021),('neckB',elbow,end,.021)]:
        start=a+Z*depth
        finish=z+Z*depth
        r.rod('brass',name,start,finish,.027,n=10)
        r.tube('enamel',name,[start+.025*Z,finish+.025*Z],.009,1.,6)
        r.rod('bronze',name,a-.061*Z,a+.057*Z,.041,n=10)
        r.rivet(name,a+.057*Z,Z,.027,'gold',n=8)
    r.gem('throat',end+.047*Z,Z,.04,'glass')

def add(r,quick=False):
    case(r);frame_arch(r);dayplate(r);cranium(r)
    sys.path.insert(0,str(HERE.parent/'Mask'))
    try:
        import face
        result=face.add(r,quick=quick)
    finally:sys.path.pop(0)
    r.socket('caughtTooth','mask',result['tooth'])
    r.socket('eyes','mask',result['eyes'])
    r.socket('head','mask',result['eyes'])
