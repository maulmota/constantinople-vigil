"""Three rigid, nested gate leaves. Build straight and rebind to the folded pose."""
from workshop import *

def pivot(r):
    # Open centre, deep groove and axial dogs. The dark central race is fixed.
    r.lathe('iron',[(.956,.632),(.965,.873),(.977,.923),(1.104,.922),(1.121,.894),(1.132,.714)],
            'underframe',48)
    b='pivot'
    r.lathe('brass',[(.954,.865),(.965,.924),(.987,.94),(1.087,.94),(1.104,.926),(1.12,.879)],b,48)
    r.lathe('enamel',[(.999,.941),(1.001,.946),(1.073,.946),(1.076,.941)],b,48,uvscale=(5,2))
    for y in [.995,1.079]:
        r.ring('gold',[0,y,0],.942,.942,.008,b,48,5)
    for i in range(32):
        a=tau*i/32
        d=radius(a);t=radius(a+pi/2)
        p=BASE+d*.945
        if i%4:
            r.plaque('gold',b,p,t,Y,[(-.012,0),(.004,-.024),(.015,0),(-.004,.024)],.006,.87)
        else:r.gem(b,p,d,.028,'glass',.55,8)
    # Radial guides free the blade below the wrists. Each outer shoe carries
    # its own rising rail. The fixed and sliding halves overlap at full travel.
    for s in [-1,1]:
        v=BASE+s*X*.174
        r.turn('bronze',b,v,Z,[(.809,.068),(.886,.078),(.936,.068),(.97,.049)],12)
        r.washer('gold',b,v+.949*Z,Z,.063,.021,n=12)
        c=PINS[0]+s*X*.174
        r.rod('iron','sled',c-Z*.212,c,.036,n=10)
        r.turn('bronze','sled',c,Y,[(-.053,.048),(.123,.044),(.173,.049),(.197,.046)],12)
        r.washer('gold','sled',c+.162*Y,Y,.051,.019,n=10)
        r.rod('brass','carriage',c-Y*.20,c,.029,n=10)
        r.gem('carriage',c+s*.024*X,X*s,.035,'glass',n=8)
        r.rod('bronze','carriage',c-X*s*.031,c+X*s*.027,.048,n=10)
    pin(r,'carriage',PINS[0],.145,.073,True)

def pin(r,b,p,w,h,show=False):
    # Ends of each cross-pin stop inside the fork cheeks above them.
    r.rod('iron',b,p-X*(w-.006),p+X*(w-.006),h*.58,n=12)
    for s in [-1,1]:
        axis=s*X;c=p+axis*w
        r.turn('brass',b,c,axis,[(-.037,h*.64),(-.03,h*.87),(-.01,h),(-.002,h),(.001,.88*h),(.001,0.)],14)
        r.turn('gold',b,c,axis,[(0,.61*h),(.002,.64*h),(.004,.55*h),(.004,0.)],10)
        if show:r.bead('glass',b,c+axis*.002,[.003,.026,.026],.97,10,5)

def gate(r,j):
    b=['heel','gate'][j];start=PINS[j]
    radius,width,high,low=(.111,.026,.134,.063) if not j else (.067,.022,.104,.073)
    # A pair of pierced cheek pieces, narrow at the stop. Interleaved hinges
    # are clear of the inner point when the three leaves fold back together.
    for side in [-1,1]:
        x=side*X;off=start+x*radius
        def plane(z,h,d):return off+z*Z+h*Y+x*d
        def leaf(m,q,d,w,t=1.):
            r.plaque(m,b,off+x*d,Z,-side*Y,[(z,-side*h) for z,h in q],w,t)
        shape=[(.008,-low),(.745,-low*.72),(.824,-.035),(.826,.035),(.741,.067),
               (.094,high),(.028,high*.97),(.012,high*.78)]
        leaf('brass' if j==0 else 'gold',shape,-width*.5,width)
        ridge=[(.065,high*.87),(.125,high*.84),(.7,.055),(.712,-.022),(.062,-.032)]
        leaf('enamel',ridge,width*.44,.004)
        top=fillet([plane(z,h,width*.56) for z,h in [(.028,high*.79),(.083,high*.96),(.389,high*.5+.032),(.735,.065),(.806,.032)]],10)
        r.tube('gold',b,top,.011 if not j else .008,1.,6,cap=True)
        # The lit side is continuous at full extension, even from below.
        edge=[plane(z,h,0) for z,h in [(.04,-low*.76),(.149,-low),(.36,-low*.91),(.71,-low*.72),(.8,-.038)]]
        r.tube('pearl',b,edge,.017 if not j else .012,.96,7,axis=X,r2=.012,cap=True)
        for q,h in [(.13,.53),(.268,.41),(.407,.32),(.551,.23)]:
            w=.052 if not j else .049
            height=(high+.02)*h
            loc=plane(q,.005+height*.32,width*.56+.001)
            leaf('gold',[(q-w,.008),(q,.008+height),(q+w,.008),(q,-.012)],width*.51,.008,.94)
            if not j:
                leaf('bronze',[(q-w*.54,.008),(q,.008+height*.68),(q+w*.54,.008),(q,-.004)],width*.81,.006)
                r.rivet(b,loc+x*.009,x,.011,'ivory',n=6)
        # Returning flange catches the two joint barrels.
        r.rod('bronze',b,off+.009*Z,off+LINK*Z,.023,.85,8)
    pin(r,b,PINS[j+1],.141 if j==0 else .094,.061 if not j else .046,True)

def point(r):
    p=PINS[2];b='lancet'
    # A real fluted spear, including the counter-bevel on the underside.
    a=np.linspace(0,tau,13)[None,:]
    profile=np.array([[.003,.028,.048],[.059,.037,.083],[.113,.038,.12],[.592,.033,.058],
                      [.676,.038,.074],[.728,.04,.063],[.788,.016,.031],[LINK,0.,0.]])
    z,w,h=profile.T[...,None]
    x=w*np.sin(a)
    y=-h*np.cos(a)
    y=np.where(y<0,.388*y,y)
    r.net('brass',p+vec(x,y,z),b,uv=np.stack(np.broadcast_arrays(a/tau,1-z*2),-1))
    for s in [-1,1]:
        f=p+X*s*.033
        r.tube('ivory',b,fillet([f+[0,.008,.056],f+[0,.026,.137],f+[0,.013,.47],f+[0,0,.695]],10),
               .009,.94,6,axis=X,r2=.018,cap=True)
        for z in [.123,.259,.39,.519]:
            r.rivet(b,p+X*s*.037+Y*.006+Z*z,s*X,.009,'gold')
    end=PINS[-1]
    origin=end-Z*.105
    r.turn('gold',b,origin,Z,[(-.081,.025),(-.059,.043),(-.032,.044),(-.025,.033)],12)
    # Flared lens with a single bright axis and a rotating, slotted shutter.
    b='lens'
    r.turn('glass',b,origin,Z,[(-.033,.025),(-.018,.041),(.041,.043),(.081,.027),(.104,.004),(.105,0)],12)
    r.turn('focus',b,origin,Z,[(.069,.033),(.082,.029),(.098,.017),(.105,0.)],12)
    for s in [-1,1]:
        v=origin+Y*s*.039
        r.tube('gold',b,[v-Z*.037,v+Y*s*.016-Z*.005,v+Y*s*.02+Z*.034,v+Z*.08],
               [.013,.012,.01,.004],1.,7,cap=True)
        r.bead('focus',b,v+Y*s*.011+Z*.018,[.009,.018,.048],1.,9,5)

def fan(r):
    # Two rising leaves on one driven shaft make a single triangular vane
    # in the side view. Closed, the leaves nest against the lower cheek.
    for i,b in enumerate(['finA','finB']):
        x=.131+.009*i
        for sign in [-1,1]:
            c=PINS[0]+sign*x*X
            def plate(mat,polygon,depth,w=.004):
                r.plaque(mat,b,c+X*sign*depth,Z,-Y*sign,[(z,-sign*h) for z,h in polygon],w)
            plate('bronze' if i==0 else 'brass',[(.048,-.038),(.662,-.034),(.752,-.006),
                  (.738,.042),(.62,.062),(.089,.109),(.058,.096),(.037,.028)],-.002)
            plate('enamel',[(.068,-.031),(.643,-.008),(.69,.023),(.078,.084)],.002,.002)
            for j in range(4):
                h=.046*(1.-.173*j)
                z=.145+.129*j
                plate('gold',[(z-.042,.014),(z,.014+h),(z+.065,.014),(z,.014-h)],.004,.002)
            if i==1:
                r.tube('pearl',b,[c+Z*z+Y*y for z,y in [(.052,.091),(.084,.108),(.306,.087),(.65,.055),(.739,.035)]],
                       .009,1.,7,r2=.008,axis=X,cap=True)
                r.rivet(b,c+.738*Z,sign*X,.015,'gold',n=8)
    r.rod('iron','heel',PINS[0]+.738*Z-X*.144,PINS[0]+.738*Z+X*.144,.018,n=10)

def add(r):
    pivot(r);gate(r,0);gate(r,1);fan(r);point(r)
