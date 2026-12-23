"""The captain winds with his right hand and arrests the train with his left.
The crank carries the grip. Fingers are built against the real cylindrical bore.
"""
from workshop import *

def mechanism(r,k,s):
    mount=axle(s);shaft='crank'+k
    r.turn('bronze','thorax',mount,Z,[(-.37,.079),(-.22,.108),(-.052,.109),(-.033,.16),
                  (.004,.155),(.027,.124),(.029,0.)],20)
    r.washer('gold','thorax',mount-.001*Z,Z,.164,.026,n=22)
    r.turn('iron',shaft,mount,Z,[(0,.091),(.028,.124),(.071,.122),(.11,.098),(.141,.077),(.146,.0)],18)
    r.washer('brass',shaft,mount+.075*Z,Z,.126,.025,n=18)
    # A winding crank on the right. The left hand lifts a forked restraint.
    endpoint=handle(s)
    root=mount+.142*Z
    terminal=endpoint-.223*Z
    axis=unit(terminal-root)
    cross=unit(np.cross(Z,axis))
    c=root-axis*(.091 if s<0 else .054)
    r.tube('brass',shaft,[c,root,root+(terminal-root)*.58,terminal],[.051,.082,.040,.058],1.,10,
           r2=[.038,.052,.028,.031],axis=cross,cap=True)
    r.tube('enamel',shaft,[c+.035*Z,root+.043*Z,terminal+.031*Z],[.028,.038,.016],1.,8,
           axis=cross,r2=.008,cap=True)
    r.gem(shaft,root+.052*Z,Z,.041,'glass',.51,10)
    if s<0:
        for side in [-1,1]:
            loop=fillet([root-.024*axis,c+cross*.077*side,c-axis*.076+cross*.055*side,
                         c-axis*.096,c-axis*.062-cross*.016*side,c-axis*.025],14)
            r.tube('gold',shaft,loop,.016,1.,7,cap=True)
    else:
        for side in [-1,1]:
            v=fillet([root,c+side*cross*.066,c-.046*axis+side*cross*.052,c-.068*axis+side*cross*.035],9)
            r.tube('brass',shaft,v,.024,.97,8,r2=.015,axis=cross,cap=True)
            r.rivet(shaft,v[-1]+Z*.013,Z,.017,'ivory')
    # The whole leather grip is within the same moving bearing as the hand.
    p=endpoint
    r.turn('gold',shaft,p,Z,[(-.246,.046),(-.231,.064),(-.182,.062),(-.163,.042),
              (-.148,.073),(-.126,.071),(-.121,.045)],14)
    r.turn('iron',shaft,p,Z,[(-.13,HAND_R),(.132,HAND_R)],20)
    for z in [-.118,.117]:
        r.washer('brass',shaft,p+z*Z,Z,.062,.015,n=16)
    r.turn('brass',shaft,p,Z,[(.112,.042),(.128,.078),(.151,.077),(.16,.06),(.165,.044),(.165,0.)],16)
    r.gem(shaft,p+Z*.163,Z,.042,'glass' if s<0 else 'ivory',.57,10)

def finger(r,b,p,s,index):
    # Four individually vaulted metal knuckles. Their inner arcs compress
    # the wrap by about 2 mm. Pin centres stay outside the gripping cylinder.
    z=[-.078,-.026,.026,.078][index]
    width=[.021,.023,.023,.020][index]
    start=[7,11,13,10][index]
    stop=[198,212,215,203][index]
    t=np.radians(np.linspace(start,stop,20))
    def axis(a):return vec(s*np.cos(a),np.sin(a),0)
    def sample(a):
        f=(a-radians(start))/radians(stop-start)
        d=axis(a)
        return p+d*(HAND_R+width-.001+.004*(1-f))[...,None]+vec(0,0,z+.006*np.sin(f*pi)*(index-1.5))
    q=sample(t)
    r.tube('iron',b,q,width*.93,.9,7,axis=Z,r2=width*.96,cap=True)
    for j,(a,c) in enumerate([(0,6),(7,13),(14,19)]):
        h=t[a:c+1]
        u=np.linspace(0,1,len(h))
        rr=width*(.81+.23*np.power(np.sin(u*pi),.46))
        r.tube('brass' if j<2 else 'ivory',b,q[a:c+1],rr,.986,9,axis=Z,r2=rr,cap=True)
        if j<2:
            r.tube('gold',b,q[a:c+1]+axis(h)*width*.92,.0047,.9,5,axis=Z,r2=.0038)
    for j in [6,13]:
        r.rod('bronze',b,q[j]-Z*width,q[j]+Z*width,width*.89,n=8)
        if index in (0,3):
            side=-1 if index==0 else 1
            r.rivet(b,q[j]+Z*side*width,Z*side,width*.66,'gold',n=7)
    return q[0]

def hand(r,k,s):
    b='hand'+k
    p=handle(s);a=p+wrist(s)
    r.bead('iron',b,a,[.081,.077,.075],1.,12,7)
    r.bead('bronze',b,p+V(s*.123,.036,-.009),[.071,.089,.108],.92,14,8)
    # Scalloped backplate and splayed metacarpals.
    for i in range(4):
        start=finger(r,b,p,s,i)
        q=fillet([a-.012*X*s,p+V(.146*s,.064,(i-1.5)*.042),start+.035*s*X,start],6)
        r.tube('brass',b,q,.021,1.,8,r2=.024,axis=Z,cap=True)
        r.rivet(b,q[2]+Y*.018,Y,.011,'gold')
    cap=p+V(.156*s,.043,.01)
    r.bead('enamel',b,cap,[.038,.066,.094],1.,12,7)
    r.gem(b,cap+X*s*.037,X*s,.038,'glass')
    thumb=np.radians([21.,-1.,-29.,-54.,-81.,-102.,-113.])
    path=p+vec(s*np.cos(thumb)*[.145,.128,.108,.092,.083,.081,.083],
               np.sin(thumb)*[.144,.123,.102,.091,.082,.082,.081],
               [-.068,-.039,-.017,.004,.018,.037,.046])
    r.tube('bronze',b,path,[.042,.04,.034,.035,.034,.029,.022],.95,10,axis=Z,cap=True)
    r.tube('ivory',b,path[-3:], [.034,.031,.021],1.,9,axis=Z,cap=True)
    r.rivet(b,path[3]+.031*Z,Z,.019,'gold')
    # The hinge axis passes through the actual wrist joint, with a socket
    # on the independently solved forearm for the offline gap measurement.
    r.washer('gold',b,a,Z,.081,.034,n=14)

def sleeve(r,k,s):
    shoulder_pt,elbow,w=arm(s)
    upper='upper'+k;lower='fore'+k
    d=unit(elbow-shoulder_pt)
    axis=unit(np.cross(d,w-elbow))
    e=unit(np.cross(d,axis))
    r.bead('bronze',upper,shoulder_pt,[.174,.18,.172],1.,16,9)
    r.turn('brass',upper,shoulder_pt,d,
        [(.035,.133),(.052,.179),(.085,.197),(.155,.177),(.226,.134),(.259,.116),(.266,.097)],16)
    r.washer('gold',upper,shoulder_pt+.081*d,d,.20,.027,n=18)
    r.turn('enamel',upper,shoulder_pt,d,[(.094,.196),(.168,.173),(.201,.151)],16)
    r.washer('gold',upper,shoulder_pt+.201*d,d,.154,.02,n=16)
    # A fan of lobed shoulder lames, attached at the root. Their outer
    # ribs frame an open joint rather than a painted shoulder.
    for j in [-2,-1,0,1,2]:
        a=(j-.5)*.48
        direction=around(d,degrees(a))@Y
        direction=unit(direction-d*(direction@d))
        z=unit(np.cross(d,direction))
        tip=.246+.067*(1-abs(j)/2)
        q=np.array([shoulder_pt+d*pos+direction*rad for pos,rad in
             [(-.071,.132),(-.01,.195),(.058,.216),(.145,.21),(tip-.029,.174),(tip,.147)]])
        r.tube('brass',upper,q,[.021,.041,.050,.058,.046,.022],.98,8,
               r2=[.022,.024,.023,.021,.013,.007],axis=z,cap=True)
        r.tube('gold',upper,q+direction*.017,[.008,.009,.009,.007,.006,.003],1.,5)
        if j%2==0:r.rivet(upper,q[3]+direction*.024,direction,.014,'ivory')
    r.rod('iron',upper,shoulder_pt+d*.207,elbow,(.105,.074),n=12)
    for i in range(5):
        direction=cos(tau*i/5)*e+sin(tau*i/5)*axis
        r.rod('brass',upper,shoulder_pt+.213*d+direction*.109,elbow-.06*d+direction*.08,
              (.023,.018),n=8)
    r.washer('brass',upper,elbow-d*.115,d,.113,.05,n=14)
    # Faceted elbow spindle and dark knurled pivot.
    r.bead('iron',lower,elbow,.124,.94,14,7)
    for side in [-1,1]:
        n=axis*side
        c=elbow+n*.11
        r.turn('bronze',upper,c,n,[(-.06,.095),(-.018,.134),(.026,.131),(.038,.103),(.046,.063),(.046,0)],16)
        r.washer('gold',upper,c+.021*n,n,.136,.018,n=16)
        r.gem(upper,c+.046*n,n,.068,'glass',.48,10)
    d=unit(w-elbow)
    r.turn('bronze',lower,elbow,d,[(.041,.096),(.111,.115),(.14,.105),(.26,.091),
           (.421,.077),(.51,.086),(.55,.082),(.589,.065)],14)
    r.turn('enamel',lower,elbow,d,[(.206,.098),(.244,.103),(.342,.109),(.434,.097),(.493,.084)],18)
    for i in range(6):
        radial=around(d,i*60)@axis
        path=[elbow+d*z+radial*rad for z,rad in [(.14,.095),(.229,.108),(.341,.114),(.45,.099),(.49,.083)]]
        r.tube('gold' if i%3==0 else 'brass',lower,path,[.016,.013,.012,.011,.009],1.,6,cap=True)
    for z,rad in [(.162,.121),(.21,.115),(.488,.103),(.531,.095)]:
        r.washer('brass' if z<.2 else 'gold',lower,elbow+z*d,d,rad,.027,n=16)
    r.rod('iron',lower,w-.08*d,w,.064,n=10)
    # Two opposing pendant chains move independently under load.
    b='pendant'+k
    a=r.pivots[b]
    for j in range(4):
        p=a-Y*(.03+.055*j)
        r.ring('brass',p,.026,.042,.008,b,10,5,rotation=ry((j%2)*90)@rx(90))
    p=a-Y*.266
    r.bead('glass',b,p,[.045,.066,.036],1.,10,6)
    r.ring('gold',p,.045,.036,.007,b,12,5)
    r.bead('gold',b,p-Y*.067,.019,1.,8,4)

def add(r):
    for k,s in SIDES:
        mechanism(r,k,s);sleeve(r,k,s);hand(r,k,s)
