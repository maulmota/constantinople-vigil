"""An articulated skirt over two ball-jointed, lead-soled sabatons."""
from workshop import *

def boot(r,k,s):
    c=ankle(s)-STAND*Y;b='foot'+k
    before={key:len(items) for key,items in r.parts.items()}
    # The broad sole has real flat ground contacts from heel to forefoot.
    profile=[(0.,.151,.273,.047),(.012,.171,.307,.058),(.044,.178,.311,.062),
        (.062,.172,.305,.061),(.069,.157,.295,.067)]
    r.lathe('iron',[(0.,0.,0.,.047),*profile,(.07,.0,.0,.067)],b,20,1.,c)
    r.lathe('gold',[(.036,.181,.311,.063),(.046,.182,.313,.063),(.054,.178,.309,.062)],b,20,.83,c)
    r.lathe('bronze',[(.053,.171,.294,.065),(.079,.181,.312,.061),(.122,.174,.292,.049),
         (.16,.147,.238,.023),(.182,.141,.161,-.023),(.231,.122,.124,-.016),
         (.245,.098,.112,0),(.245,0.,0.,0.)],b,22,1.,c)
    # Overlapping instep shingles with gilt nail rows.
    for i in range(3):
        t=np.linspace(-1.38,1.38,11)[None,:]
        v=np.array([0,.08,.87,1])[:,None]
        offset=i*.068+.092*v
        x=(.144+.025*np.sin(pi*offset/.33))*np.sin(t)
        y=.119+.039*np.cos(t)+(.062-.16*offset)*np.cos(.79*t)
        z=.098+.833*offset+.021*np.cos(t)-.01*np.sin(3*t)
        p=c+vec(x,y,z)
        r.net('enamel' if i!=2 else 'brass',p,b,reverse=True,wrap=False)
        r.tube('gold',b,p[-1],.008,.93,6)
        if not i%2:
            for j in [2,5,8]:r.rivet(b,p[2,j],Y,.011,'gold',n=6)
    r.turn('iron',b,c+V(0,.172,0),X,[(-.181,.046),(-.142,.09),(.142,.09),(.181,.046)],12)
    for sign in (-1,1):
        m=c+.172*Y+X*sign*.158
        r.gem(b,m,X*sign,.066,'glass',.49,10)
    r.washer('brass',b,c+Y*.228,Y,.14,.056,n=14)
    # Widen the cast shoe about its ground datum. Each nail and each
    # enamel plate is forged into that profile with corrected normals.
    size=V(1.19,1.105,1.)
    for key,items in r.parts.items():
        for j in range(before.get(key,0),len(items)):
            p,n,u,a,w,d,f=items[j]
            items[j]=(c+(p-c)*size,unit(n/size),u,a,w,d,f)

def limb(r,k,s):
    a,b,c=leg(s)
    d=unit(b-a);e=unit(c-b)
    leg_id='thigh'+k;calf='calf'+k
    r.bead('iron',leg_id,a,.147,1.,12,7)
    r.turn('bronze',leg_id,a,d,[(.02,.117),(.107,.151),(.174,.135),(.351,.102),(.4,.119),(.502,.074)],14)
    r.washer('gold',leg_id,a+.14*d,d,.149,.039,n=14)
    r.washer('brass',leg_id,a+.383*d,d,.133,.034,n=14)
    r.turn('iron',calf,b,e,[(0,.091),(.111,.137),(.148,.129),(.334,.089),(.46,.072)],14)
    r.turn('enamel',calf,b,e,[(.14,.13),(.19,.128),(.283,.102),(.375,.093)],16)
    for i in range(6):
        v=around(e,i*60.)@unit(np.cross(e,Z if abs(e@Z)<.9 else X))
        r.tube('brass',calf,[b+.126*e+v*.133,b+.226*e+v*.12,b+.37*e+v*.092],
               [.017,.013,.019],1.,6)
    r.washer('brass',calf,b+.153*e,e,.144,.039)
    r.washer('gold',calf,b+.37*e,e,.11,.036)
    knee='kneeCap'+k
    # The lower iron lip bears the weight when the keeper kneels.
    r.bead('iron',knee,b,[.144,KNEE,.145],.97,16,10)
    for sign in [-1,1]:
        h=X*sign
        r.turn('brass',knee,b,h,[(.101,.074),(.124,.117),(.156,.115),(.167,.076),(.17,.0)],12)
        r.rivet(knee,b+.171*h,h,.047,'gold')
    r.turn('brass',knee,b,Z,[(.041,.114),(.076,.14),(.109,.127),(.14,.093),(.15,.034),(.15,0)],16)
    r.gem(knee,b+.144*Z,Z,.077,'glass',.61,12)
    for j in range(8):
        r.rivet(knee,b+Z*.127+.104*spoke(tau*j/8),Z,.011,'gold',n=6)

def skirt(r,k,s):
    b='skirt'+k
    # Five tilting lappets on each flank. The split front leaves both feet,
    # the kneeling stop and the entire execution approach clear.
    for j in range(5):
        a=s*(.895+j*.347)
        center=radius(a)
        u,v=grid(8,6)
        depth=[.272,.398,.462,.391,.301][j]
        turn=a+(u-.5)*.36*(1.-.202*v**1.7)+s*.055*v
        y=.93-v*(depth-.044*(2*u-1)**2)
        rad=.812+.142*v+.041*np.sin(pi*v)+.016*np.sin(pi*u)
        p=vec(rad*np.sin(turn),y,rad*np.cos(turn))
        r.net('brass' if j%2==0 else 'bronze',p,b,uv=np.stack([u*.55,1.-v*.72],-1),reverse=True,wrap=False)
        for points in (p[:,0],p[:,-1],p[-1]):
            r.tube('gold',b,points,.009,.91,5)
        q=p[1:-1,1:-1]+center*.004
        r.net('enamel',q,b,reverse=True,wrap=False)
        for h in [0,-1]:r.tube('brass',b,q[:,h],.007,1.,5)
        # Inset palmette. A larger central lozenge breaks the repetition.
        c=q[2,3]+center*.009
        ux=radius(a+pi/2)
        w=.043 if j!=2 else .062;d=.128*depth/.46
        r.plaque('gold',b,c,ux,Y,[(0,-d),(-w,-.008),(0,d*.85),(w,-.008)],.008)
        r.gem(b,c+center*.01,center,w*.54,'ivory',.55,7)
        for t in [1,7]:r.rivet(b,p[0,t]+center*.015,center,.017,'gold',n=7)

def stole(r):
    # The little split apron hangs below the drive. Recess the gold star
    # against a dark field. The slit reveals the step and the kneeling stops.
    b='underframe'
    for s in [-1,1]:
        u,v=grid(9,9)
        x=s*(.012+.169*u+(.026+.047*u)*v*v)
        y=.911-v*(.446-.118*abs(2*u-1.)-.026*u)
        z=.786+.068*np.sin(v*pi*.79)+.021*np.cos(u*tau)-.109*x*x
        p=vec(x,y,z)
        r.net('bronze',p,b,reverse=s>0,wrap=False)
        r.net('enamel',p[1:-1,1:-1]+.006*Z,b,reverse=s>0,wrap=False)
        for line in [p[:,0],p[:,-1],p[-1]]:
            r.tube('gold',b,line,.012,.94,6)
        for line in [p[1:-1,1],p[1:-1,-2],p[-2,1:-1]]:
            r.tube('brass',b,line+.005*Z,.005,.98,5)
        c=V(s*.109,.732,.856)
        r.plaque('gold',b,c,X,Y,[(0,.096),(-.043,0),(0,-.111),(.043,0)],.009)
        r.gem(b,c+Z*.009,Z,.026,'glass',n=8)
        for j in (2,7):
            r.rivet(b,p[1,j]+.008*Z,Z,.014,'gold')

def add(r):
    stole(r)
    for k,s in SIDES:
        boot(r,k,s);limb(r,k,s);skirt(r,k,s)
