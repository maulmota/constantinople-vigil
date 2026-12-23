"""Matched ash sweeps, each working inside a swivel and pinned bronze thole."""
from marine import *

# Length, lower edge, upper edge, crown thickness. The first half of the
# heel sits behind the rod. The toes below the bronze caps are real vertices.
EDGE=np.array([
 [1.310,-.042,.043,.044],[1.382,-.048,.062,.050],
 [1.431,-.056,.092,.045],[1.489,-.071,.166,.038],
 [1.565,-.092,.222,.034],[1.590,-.093,.237,.034],
 [1.706,-.089,.267,.031],[1.876,-.083,.295,.030],
 [2.023,-.074,.308,.029],[2.136,-.061,.316,.027],
 [2.208,-.046,.315,.026],[2.245,-.035,.289,.025],
 [2.293,-.019,.228,.023],[2.326,-.006,.146,.019],
 [2.343,-.001,.062,.014],[2.350,0.,0.,0.]])
PROFILE=PchipInterpolator(EDGE[:,0],EDGE[:,1:])

def blade_point(side,y,u,lift=0):
    y,u=np.broadcast_arrays(y,u)
    lo,hi,thick=np.moveaxis(PROFILE(y),-1,0)
    # A carved ridge above the waterline with two narrow, burnished bevels.
    pct=np.interp(u,[0,.028,.074,.24,.314,.398,.48,.83,.93,.971,1],
                    [0,.515,.72,.79,.98,1.,.837,.697,.602,.514,0])
    return vec(side*(thick*pct+lift),y,lo+(hi-lo)*u)

def sweeps(r,k,s):
    o=lock(s)
    bind_frame=bind(s)
    axis=bind_frame[:,1]
    b='oar'+k
    def at(pts):return np.asarray(pts)@bind_frame.T+o
    r.lathe('ash',[
        [-INBOARD,0],[-INBOARD,.021],[-.694,.046],[-.674,.061],[-.656,.062],
        [-.637,.048],[-.43,.044],[-.393,.052],[-.332,.052],[-.24,.062],[.181,.066],
        [.435,.063],[.861,.049],[1.246,.044],[1.34,.047],[1.421,.046],[1.555,.028],
        [1.714,.012],[1.78,0]],b,14,.80,o,bind_frame,uvscale=(.37,.96))
    r.lathe('pitch',[[-.648,.046],[-.64,.050],[-.426,.049],[-.41,.046]],b,14,.95,o,bind_frame)
    # Seven waxed cord turns under the palm. Grip width .216 m.
    r.strand('hemp',b,o-axis*.639,o-axis*.426,.0495,7,.0037,tint=.63)
    for z,w,rad,m in [(-.66,.019,.065,'brass'),(-.403,.025,.058,'brass'),
                      (-.32,.084,.059,'madder'),(-.251,.033,.066,'hemp'),
                      (-.143,.071,.081,'iron'),(.142,.068,.082,'iron'),
                      (.17,.023,.085,'brass'),(.267,.126,.071,'pitch'),(.338,.045,.069,'brass'),
                      (1.091,.10,.051,'madder'),(1.158,.029,.052,'brass'),(1.275,.123,.051,'pitch')]:
        r.band(m,b,o+axis*z,axis,rad+.0035,w,18,.93,relief=.010)
    r.strand('hemp',b,o+axis*1.203,o+axis*1.333,.055,4,.006)
    # White ash blades with tar heels, narrow pitch edge, a red waterline
    # and three dark graduations for the pilot to read in the half-light.
    for d in (-1,1):
        def patch(m,y,t,h=0,c=1.):
            q=at(blade_point(d,y,t,h))
            uv=np.stack(((t-.5)*.39+.073*(d+1),1.07-y),-1)
            r.net(m,q,b,c,uv,reverse=d>0,wrap=False)
        y=EDGE[:,0]
        for lo,hi,m,tint in [(0,.068,'pitch',1.),(.068,.091,'brass',.90),
                              (.091,.917,'ash',1.),(.917,.973,'pitch',1.),(.973,1,'brass',1.)]:
            w=np.unique(np.clip(np.r_[.028,.074,.24,.314,.398,.48,.83,.93,.971,lo,hi],lo,hi))
            yy=y
            if m=='ash':
                w=np.unique(np.r_[w,np.linspace(lo,hi,14)])
                yy=np.unique(np.r_[yy,np.linspace(1.885,2.342,18)])
            u,v=np.meshgrid(w,yy)
            if m=='ash':
                tint=.90+.1*np.exp(-((u-.36)/.115)**2)-.15*(u>.79)
                # The wet line follows the pooled water across old grain.
                # Salt bleaches the outer crust and darkens the knifed tip.
                stain=2.050+.072*(u-.43)+.021*np.sin(u*17+s*2)+.009*np.cos(u*43+.9*d)
                wet=smooth((v-stain+.031)*27.)
                pooling=np.maximum(0.,np.sin(22.*u+18.*v)*(np.cos(8*u+3*v)*.5+.5))
                depth=smooth((v-2.13)*5.)
                tone=np.array([.382,.527,.535])[None,None]+.21*pooling[...,None]
                tint=tint[...,None]*mix(np.ones(3),tone,wet[...,None])
                tint*=1.-.38*depth[...,None]
                rim=np.exp(-((v-stain+.022)/.021)**2)
                tint+=.192*rim[...,None]*[.53,.84,1.]
            patch(m,v,u,0,tint)
        for base,span,high,colour,shade in [
                (1.519,.057,.917,'madder',.89),(1.591,.014,.917,'madder',.82),
                (1.699,.038,.778,'pitch',1.),(1.814,.039,.655,'pitch',1.),
                (1.929,.037,.529,'pitch',1.),(2.112,.060,.917,'madder',.92),
                (2.199,.014,.917,'brass',1.)]:
            u,v=np.meshgrid(np.unique(np.clip([.091,.24,.314,.398,.48,.83,high],.091,high)),[0,.5,1.])
            t=base+span*v+.054*(u-.37)
            tint=np.broadcast_to(shade,(3,))*(np.array([.52,.77,.73]) if base>2.08 else 1.)
            patch(colour,t,u,.00165,tint)
        # A long tapering spline left proud on the face of each blade.
        t=np.linspace(1.412,2.262,16)
        v=.356+.052*np.sin((t-1.412)*pi)
        sp=at(blade_point(d,t,v,.0005))
        rad=np.linspace(.015,.003,len(t))
        r.sweep('ash',sp,rad,b,.61,n=6)
        # Copper stitch repair across a checked corner under the black edge.
        for z in (1.672,1.876,2.066,2.213):
            p=at(blade_point(d,z,.951))
            r.stud('brass',b,p,bind_frame[:,0]*d,.014,.008,7)
        # Stem-eye painted in the larger interval between gauge and tip.
        u,v=grid(12,2)
        h=1.993+.131*(u-.31)
        t=.717+(v-.5)*(.226*np.sin(pi*u))
        patch('pitch',h.T,t.T,.0025,.91)
        p=at(blade_point(d,2.019,.715,.003))
        r.stud('brass',b,p,bind_frame[:,0]*d,.019,.008,9)
        r.stud('elm',b,p+d*bind_frame[:,0]*.007,bind_frame[:,0]*d,.010,.004,7)
        # Bronze clinch nails with dark iron washers restrain a split at
        # each toe. Verdigris follows the water, interrupting the red band.
        rng=np.random.default_rng(134+(s+1)*13+d)
        for y0,t0 in [(1.452,.53),(2.237,.184),(2.227,.535),(2.217,.845)]:
            n=bind_frame[:,0]*d
            p=at(blade_point(d,y0,t0,.001))
            c=[.52,.92,.79] if y0>2 else [.82,.86,.80]
            r.stud('iron',b,p,n,.020,.006,8,tint=.74)
            r.stud('brass',b,p+n*.004,n,.014,.009,8,tint=c)
            if y0>2.:
                u,v=grid(1,6)
                t=t0+(2*u-1)*(.021+.017*v)*np.sqrt(v)+.011*np.sin(v*pi*1.4)
                y=y0+.093*(v-1.)
                patch('ash',y,t,.0022,[.157,.243,.185])
        # Oblique scratches, exposed end grain and a bright briny lip.
        # Keep every stroke inside the cutting profile at the floor.
        for j in range(14):
            u,v=grid(1,5)
            base=rng.uniform(.055,.885)
            y1=rng.uniform(2.241,2.334)
            w=rng.uniform(.003,.013)
            t=base+(2.*u-1.)*w*np.sin(pi*(v+.045)*.90)+rng.uniform(.051,.14)*v
            y=y1-(1.-v)*rng.uniform(.085,.274)
            patch('ash' if j%4 else 'elm',y,t,.00265,
                  [.648,.802,.781] if j%3 else [.187,.206,.211])
        # A hairline split with a glint of fresh wood on the lower cheek.
        u,v=grid(1,7)
        c=.162+.104*v+.009*np.sin(14*v)+.015*np.sin(v*25.)
        patch('pitch',2.113+.214*v,c+.012*u,.003)
        patch('ash',2.113+.214*v,c+.008*(u-1.),.0031,[.93,.82,.66])
        u,v=grid(21,1)
        us=.091+.825*u
        ys=2.032+.072*(us-.43)+.021*np.sin(us*17+s*2)+.009*np.cos(us*43+.9*d)
        patch('ash',ys+v*.006,us,.002,[.772,.927,.875])

def thole(r,k,s):
    # The cheeks of the lock rotate around the upright kingpin. Its bearings
    # remain on the horizontal trunnion while the blade elevates and rolls.
    c=lock(s)
    frame=shaft(s,REST[0],0.)
    b='yoke'+k
    axis=frame[:,0]
    def at(q):return np.asarray(q)@frame.T+c
    r.lathe('iron',[[-.295,.097],[-.252,.106],[-.208,.081],[-.176,.070],
                    [-.128,.067],[-.105,.056]],'keel',16,.74,c)
    for y,rad,w in [(-.229,.107,.027),(-.175,.086,.044)]:
        r.band('brass','keel',c+Y*y,Y,rad,w,14)
    r.lathe('iron',[[-.182,.076],[-.151,.082],[-.115,.080],[-.091,.072]],b,14,.81,c)
    r.lathe('pitch',[[-.046,.063],[-.034,.082],[.034,.082],[.046,.063]],'oar'+k,14,.88,c,frame)
    r.ring('brass',c,.084,.084,.022,'oar'+k,18,7,rotation=frame)
    for d in (-1,1):
        run=at([[d*.129,0,-.019],[d*.135,0,-.062],[d*.115,0,-.104],[d*.066,0,-.136],[0,0,-.152]])
        r.sweep('brass',run,[.040,.039,.041,.036,.032],b,.78,n=8,axis=frame[:,1])
        r.sweep('iron',[c+d*axis*.074,c+d*axis*.157],.041,b,.88,n=9,cap=True)
        r.stud('brass',b,c+d*axis*.149,d*axis,.065,.041,12)
        r.stud('iron',b,c+d*axis*.188,d*axis,.031,.012,6)
