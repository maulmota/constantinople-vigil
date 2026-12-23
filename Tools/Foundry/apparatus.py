"""Crown beam, feet, cast shoulders, hinge rods and the counterbalancing hand."""
from casting import *
from bell import BRONZE,GOLD,OX,IRON,EMBER,WHITE
RED='copper'
GUN='soot'
MIRROR='polished mask'

def bearing(r,b,o,direction,rad,cap=False):
    """A flanged axle pin. The black socket and projecting boss read in side view."""
    d=unit(direction)
    a=pointing(d,Y if abs(d[1])<.78 else X)
    r.lathe(IRON,[[-.35*rad,rad*.83],[-.16*rad,rad],[.034*rad,.99*rad],[.13*rad,.89*rad],
                  [.14*rad,0]],b,14,.92,loc=o,rotation=a)
    r.stud(GOLD,b,o+d*.12*rad,d,.806*rad,.17*rad,n=14)
    r.stud(OX,b,o+d*.27*rad,d,.611*rad,.119*rad,n=12)
    r.stud(MIRROR if not cap else 'lapis',b,o+d*.362*rad,d,.421*rad,.21*rad,n=9)
    if cap:
        for i in range(8):
            theta=i*pi/4
            v=polar(theta)@a.T
            q=o+.284*rad*d+v*rad*.71
            r.stud(GOLD,b,q,d,.076*rad,.058*rad,.96,n=5)

def bridge(r):
    b='yoke'
    # The cast bell hangs on a sturdy yoke, its central lug visible behind
    # the forehead. The load path continues inside the bore to the hip fork.
    r.lathe(IRON,[[1.169,.171],[1.22,.26],[1.46,.204],[2.56,.121],[2.782,.181],
                  [2.976,.19],[3.145,.123],[3.27,.084]],'chassis',16,.84,loc=[0,0,-.166])
    r.sweep(IRON,[[-.496,1.21,0],[0,1.359,-.171],[.496,1.21,0]],.126,'chassis',n=10,cap=True)
    # Paired bronze crossbars around the upper shell. Raised fan-shaped
    # shoulder lugs lift each arm clear of the shell even on backswings.
    for k,s in SIDES:
        p=curve([s*X*.066+Y*2.861, V(.413*s,2.925,-.08),V(.773*s,2.814,-.094),
                 V(.957*s,2.732,-.011)],12)
        rr=np.interp(np.linspace(0,1,len(p)),[0,.35,.69,1],[.121,.146,.124,.189])
        r.sweep(IRON,p,rr,b,n=9,r2=rr*.8,axis=Y,cap=True)
        for side in (-1,1):
            e=p+vec(0,.042,.097*side)
            r.sweep(BRONZE,e,.043,b,.97,n=7)
            e=p+vec(0,.113,.038*side)
            r.sweep(GOLD,e,.017,b,.94,n=5)
        # Triangular open braces beneath the crossbar.
        q=curve([[.29*s,2.91,.017],[.497*s,2.722,.032],[.735*s,2.676,.010],[.889*s,2.717,.011]],11)
        r.sweep(BRONZE,q,np.linspace(.043,.079,len(q)),b,n=7)
        r.facet(OX,b,V(.794*s,2.64,.048),V(.64*s,3.096,.022),.102,.068,side=X,depth=.069)
        r.facet(GOLD,b,V(.765*s,2.75,.083),V(.654*s,3.056,.074),.032,.051,side=X,depth=.043)
        a=r.pivots['upper'+k]
        r.oval(OX,a,[.255,.239,.237],b,16,10,.8)
        bearing(r,b,a+Z*.18,Z,.189,True)
        bearing(r,b,a-Z*.171,-Z,.163)
        # A standing pair of cast acanthus horns catch the halo rim light.
        h=curve([a+V(-.133*s,.064,-.092),a+V(.017*s,.232,-.064),
                 a+V(.137*s,.289,-.028),a+V(.174*s,.405,.010)],11)
        r.sweep(OX,h,np.linspace(.126,.012,len(h)),b,n=8,axis=Z)
        r.sweep(GOLD,h+vec(0,0,np.linspace(.106,.007,len(h))),
                np.linspace(.026,.009,len(h)),b,n=5)
        r.facet(BRONZE,b,h[1],h[-3]+V(.171*s,.008,.052),.055,.046,side=X,depth=.058)
    r.stud(GOLD,b,V(0,2.872,.126),Z,.137,.028,n=14)
    r.stud('lapis',b,V(0,2.872,.153),Z,.072,.034,n=10)

def stanchion(r,k,s):
    """Back-swept load-bearing leg. The foot is one rigid floor contact."""
    thigh,shin,foot=[q+k for q in ('thigh','shin','foot')]
    a,c,d=[r.pivots[q] for q in (thigh,shin,foot)]
    for b,start,end,width,face in [(thigh,a,c,.169,-1),(shin,c,d,.201,1)]:
        u=np.linspace(0,1,9)
        edge=unit(end-start)
        mid=unit(np.cross(X,edge))
        p=mix(start,end,u[:,None])+np.sin(pi*u[:,None])*.037*mid*face
        radius=width*np.array([.7,.88,.94,.9,.78,.67,.61,.59,.5])
        r.sweep(IRON if b==thigh else BRONZE,p,radius,b,n=12,axis=X,r2=radius*.954,cap=True)
        for j in (-1,1):
            line=p+X*(radius[:,None]*j*.92)-mid*.044
            r.sweep(OX,line,np.linspace(.041,.025,len(p)),b,n=7)
            r.sweep(GOLD,line-mid*.035,np.linspace(.012,.007,len(p)),b,n=5)
        line=p-mid*radius[:,None]
        for i in [2,6]:
            r.collar(MIRROR,b,p[i],edge,radius[i]*1.184,.044,n=12)
        if b==shin:
            # A cast fluted shin with a central worn edge.
            for j in (-1,0,1):
                r.facet(GOLD if j==0 else OX,b,line[-2]+X*j*.046,
                        line[1]+X*j*.085,.035,.035,side=X,depth=.064,shade=.81)
            # Flared lower collars carry the load through the ankle. Keep
            # the narrow waist of each shin visible between the two bands.
            axis=pointing(edge,X)
            r.lathe(OX,[[-.102,.132],[-.062,.146],[-.021,.171],[.051,.171],
                        [.077,.164],[.089,.13]],b,18,.93,loc=p[6],rotation=axis)
            for y,rad in [(-.054,.152),(.059,.167)]:
                r.ring(GOLD,p[6]+Y@axis.T*y,rad,rad,.013,b,18,6,rotation=axis)
            for i in range(9):
                direction=axis@polar(i*tau/9.)
                r.stud(MIRROR,b,p[6]+direction*.17+.009*edge,direction,.022,.014,n=7)
    r.oval(OX,c,[.191,.178,.169],shin,13,8,.86)
    bearing(r,shin,c+X*.149*s,X*s,.127)
    r.oval(IRON,d,[.184,.184,.207],foot,16,9)
    bearing(r,foot,d+X*.164*s,X*s,.122)
    # Low, wide plinth with a flared heel and two cleats in front. Every
    # blue-black sole vertex at floor height shares the one ankle transform.
    angle=ry(11*s)
    origin=V(d[0],0,d[2])
    r.lathe(GUN,[[0,0,0,.067],[0,.201,.353,.067],[.012,.217,.376,.067],[.046,.232,.39,.084],
                 [.066,.231,.389,.084],[.078,.183,.344,.072]],foot,24,
            loc=origin,rotation=angle)
    r.lathe(BRONZE,[[.05,.233,.39,.084],[.117,.221,.39,.084],
             [.183,.191,.328,.057],[.234,.159,.212,.015],[.273,.137,.181,.002]],
             foot,24,.86,loc=origin,rotation=angle)
    for y,h,rr in [(.071,.013,.39),(.116,.008,.392)]:
        r.ring(GOLD,origin+angle@V(0,y,.084),.231,rr,h,foot,26,6,rotation=angle)
    for a in [-2.4,-1.98,-1.57,-1.16,-.76,.76,1.16,1.57,1.98,2.4]:
        normal=angle@polar(a)
        center=origin+angle@(V(.229,0,.391)*polar(a)+V(0,.095,.084))
        r.stud(MIRROR,foot,center,normal,.015,.010,n=6)
    for side in (-1,1):
        q=curve([[.084*side,.156,.145],[.107*side,.151,.260],[.097*side,.123,.368],
                 [.054*side,.086,.452],[.051*side,.05,.472]],8)@angle.T+origin
        w=np.array([.05,.088,.108,.106,.102,.082,.051,.033])
        r.sweep(OX,q,w,foot,n=9,axis=angle@X,r2=w*.738,cap=True)
        r.sweep(GOLD,q+Y*w[:,None]*.686,.015,foot,n=5)
    r.stud(GOLD,foot,origin+angle@V(0,.184,.218),angle@unit(V(0,.89,.47)),.054,.016,n=8)

def arm(r,k,s):
    upper,lower,hand=[q+k for q in ('upper','lower','hand')]
    a,c,d=[r.pivots[q] for q in (upper,lower,hand)]
    scale=1. if k=='R' else .81
    for b,start,end,is_arm in [(upper,a,c,True),(lower,c,d,False)]:
        # Leave room for the wrist joint to articulate around both shaft
        # stops. The taper is set back from the knuckles by one palm.
        u=np.linspace(.036,.94 if is_arm else (.743 if k=='R' else .846),11)
        direction=unit(end-start)
        frame=pointing(direction,Z if is_arm else X*s)
        side,front=frame[:,0],frame[:,2]
        p=mix(start,end,u[:,None])-.044*np.sin(u[:,None]*pi)*front
        rad=scale*(np.interp(u,[0,.2,.42,.73,1],[.155,.186,.125,.101,.099]) if is_arm
                   else np.interp(u,[0,.16,.47,.79,1],[.139,.167,.134,.098,.08]))
        # Dark twin rods leave a slot of daylight between a pair of long
        # forked clevises. The striking arm uses a much heavier, plated wrist.
        for j in (-1,1):
            q=p+(side*j)*rad[:,None]*.62
            r.sweep(BRONZE if is_arm else OX,q,rad*.52,b,.86,n=8,axis=front,r2=rad*.76,cap=True)
            r.sweep(GOLD,q+front*rad[:,None]*.71,np.linspace(.019,.012,len(q))*scale,b,n=5)
        r.sweep(IRON,p[2:-1],rad[2:-1]*.49,b,.79,n=8,axis=front)
        for i in ([1,2,8] if is_arm else [1,6,9]):
            r.collar(MIRROR,b,p[i],direction,rad[i]*1.22,.048*scale,n=13)
        if not is_arm:
            # Rounded raised repousse leaves on the vambrace alternate with
            # inlaid vertical strips. These plates sit beyond the wrist.
            for j in range(7):
                v=frame@polar(tau*j/7)
                tangent=unit(np.cross(v,direction))
                r.facet(BRONZE if j%2 else MIRROR,b,p[-2]+v*rad[-2]*.78,
                        p[1]+v*rad[1]*.96,.046,.041,side=tangent,depth=.053,shade=.92)
            r.oval(IRON,p[-1],[.108*scale,.105*scale,.108*scale],b,14,8)
            r.collar(GOLD,b,p[-1]-.035*direction,direction,.132*scale,.062*scale,n=14)
            r.sweep(IRON,[p[-1],end],.067*scale,b,n=12)
            if k=='R':
                wrist=mix(end,c,.171)
                r.oval(IRON,wrist,[.078,.081,.078],b,13,8)
                r.collar(MIRROR,b,mix(end,c,.193),direction,.082,.026,n=13)
    r.oval(IRON,c,np.array([.205,.186,.184])*scale,lower,14,9,.84)
    bearing(r,lower,c+X*(s*.158*scale),X*s,.153*scale,cap=False)
    bearing(r,lower,c-X*(s*.124*scale),-X*s,.121*scale)
    # A matched bronze horn identifies the elbow hinge from behind.
    t=V(.074*s,.082,-.338)*scale
    r.facet(OX,lower,c,t+c,.139*scale,.092*scale,side=X,depth=.084,shade=.78)
    r.facet(GOLD,lower,c+Y*.068,t+c+.009*Y,.042,.035,side=X,depth=.028)

def balance_hand(r):
    # Thin suspended tuning fork with an opposed spur and three separately
    # posed tines. The free hand points to the weakened edge in the echo.
    b='handL'
    c=r.pivots[b]
    r.oval(IRON,c,[.162,.176,.105],b,14,9)
    r.oval(OX,c+Z*.057,[.158,.149,.061],b,14,8)
    r.stud(GOLD,b,c+Z*.112,Z,.09,.024,n=13)
    r.stud('lapis',b,c+Z*.134,Z,.061,.027,n=12)
    spur=curve([c+V(-.116,0,.025),c+V(-.225,-.052,.072),c+V(-.236,-.158,.087),
                 c+V(-.203,-.227,.153)],10)
    r.sweep(GOLD,spur,np.linspace(.053,.007,len(spur)),b,n=8)
    for i in range(3):
        name='tine'+str(i)
        p=r.pivots[name]
        q=i-1
        h=.48-(.10 if q else 0.)
        f=curve([p,p+V(.025*q,-.082,0),p+V(.081*q,-.20,.018),
                 p+V(.086*q,-h+.073,.123),p+V(.069*q,-h,.209)],12)
        rr=np.interp(np.linspace(0,1,len(f)),[0,.16,.48,.9,1],[.052,.049,.042,.022,.003])
        r.sweep(BRONZE,f,rr,name,n=9,axis=X,r2=rr*1.24)
        r.sweep(GOLD,f+Z*rr[:,None],.36*rr,name,n=5)
        for j in (1,5):
            r.collar(MIRROR,name,f[j],unit(f[j+1]-f[j-1]),rr[j]*1.32,.045,n=8)
            r.stud(GOLD,name,f[j]+rr[j]*Z,Z,.026,.017,n=7)

def make(r):
    bridge(r)
    for k,s in SIDES:
        stanchion(r,k,s)
        arm(r,k,s)
    balance_hand(r)
