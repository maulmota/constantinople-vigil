"""Sawn weatherboards, clinker seams and the two eyes on the pilot's skiff."""
from marine import *

# Stations from stern to cutwater. Half breadth, bottom, deck.
SECTIONS=np.array([
    [-1.403,.035,.613,1.456],[-1.294,.218,.439,1.348],
    [-1.118,.437,.238,1.095],[-.902,.567,.151,.933],
    [-.638,.658,.094,.814],[-.365,.692,.067,.753],
    [-.061,.696,.057,.733],[.225,.659,.067,.727],
    [.48,.570,.083,.751],[.752,.436,.121,.816],
    [.977,.275,.182,.920],[1.139,.104,.269,1.089],[1.205,.022,.336,1.187]])
CUT=PchipInterpolator(SECTIONS[:,0],SECTIONS[:,1:],axis=0)
BOW_EYE=.873

def wall(s,z,u,h=0.):
    width,base,top=np.moveaxis(CUT(z),-1,0)
    x=width*(.245+.755*np.maximum(0.,u)**.511+.048*np.sin(pi*u))
    return vec(s*(x+h),base+u*(top-base),z)

def gallery(r,s):
    # Six separate overlapping planks. Grain follows their run from stern
    # to bow. Bright rivets and the thin wale describe it at a distance.
    b='keel'
    z0,z1=SECTIONS[0,0],SECTIONS[-1,0]
    z=np.linspace(z0,z1,31)
    u,v=np.meshgrid([0.,.165,.36,.65,.875,1.],z)
    r.net('pitch',wall(s,v,u),b,.57,uv=np.stack((u*.78,-v),-1),wrap=False,reverse=s<0)
    rng=np.random.default_rng(601 if s<0 else 919)
    for i,(lo,hi) in enumerate(zip([.0,.136,.316,.489,.668,.853],
                                   [.143,.323,.497,.676,.861,1.])):
        t,h=np.meshgrid([0.,.082,.24,.84,.94,1.],z)
        u=lo+(hi-lo)*t
        delta=.004*np.sin(h*5.+.81*i)*np.sin(t*pi)
        u+=delta
        lift=np.interp(t,[0,.08,.24,.84,.94,1.],[-.002,.029,.028,.015,.012,-.007])
        tint=np.interp(t,[0,.08,.24,.84,.94,1.],[.32,.93,.96,.79,.69,.35])
        mat=['iron','iron','elm','elm','madder','elm'][i]
        shade=[.30,.36,.83,.96,.49,.97][i]
        stain=1.-(.32+.26*np.cos(h*17.3+4*i)**4+.24*np.cos(27*h)**6)*np.exp(-t*1.8)
        fade=np.array([.42,.9,.86]) if i<2 else np.array([.93,.93,.91])
        r.net(mat,wall(s,h,u,lift),b,(tint*shade*stain)[...,None]*fade,uv=np.stack((u*.82+.11*i,1.-h),-1),
              reverse=s<0,wrap=False)
        if i>0:
            for q in [-1.287,-.99,-.657,-.295,.058,.426,.759,1.078]:
                p=wall(s,q,.69*lo+.31*hi,.027)
                axis=unit(np.cross(wall(s,q,hi)-p,wall(s,q+.01,lo)-wall(s,q-.01,lo)))*s
                r.stud('brass' if i in (3,5) else 'iron',b,p,axis,.013,.009,6,
                       tint=float(rng.uniform(.56,.89)))
    for level,size,m in [(.155,.017,'iron'),(.673,.018,'brass'),(.852,.014,'brass'),
                         (.961,.028,'pitch'),(1.,.040,'ash')]:
        shade=(.55+.139*np.sin(19.*z)**2) if m=='ash' else .71+.137*np.cos(7.*z)
        r.sweep(m,wall(s,z,level,.022),size,b,shade[:,None],n=7)
    # External frames crossed by riveted bands at the stepped stern.
    for j,at in enumerate((-1.239,-.915,-.538,.048,.493)):
        u=np.linspace(.035,.952,11)
        p=wall(s,at+(u-.47)*(.113 if at>0 else -.09),u,.032)
        r.sweep('iron' if j%2 else 'elm',p,.045,b,.54 if j%2 else .85,n=7,axis=Z,r2=.027,cap=True)
        for i in (2,6,9):
            r.stud('iron' if i==2 else 'brass',b,p[i]+X*.024*s,X*s,.022,.011,7,.85)
    # Inlaid galley eye on the prow, long enough to read in profile yet
    # wrapped around the beak to catch the front light at player height.
    def eye(u,v,lift=0.):
        z=BOW_EYE+.246*(2*u-1.)
        lid=np.maximum(0.,np.sin(u*pi))**.74
        level=.598-.137*np.sin(pi*u)+.011*u
        return wall(s,z,level+lid*v*.237,.041+lift+.027*lid*(1.-v*v))
    for m,scale,up in [('pitch',1.11,0),('brass',1.,.008),('ash',.812,.014)]:
        a,h=grid(20,5)
        patina=(.62+.143*np.cos(a*17.+h*3.)+.068*np.sin(a*31.)) if m=='ash' else .85
        r.net(m,eye(a,(2*h-1)*scale,up),b,patina,wrap=False,reverse=s>0)
    c=eye(.565,0,.014)
    normal=unit(np.cross(eye(.565,.03,.014)-c,eye(.575,0,.014)-c))*s
    r.stud('indigo',b,c,normal,.104,.024,17,.83)
    r.stud('brass',b,c+normal*.024,normal,.072,.013,16)
    r.stud('pitch',b,c+normal*.034,normal,.061,.015,13)
    r.stud('lens',b,c+normal*.048,normal,.026,.007,11)
    # Down-curled painted lash and three short marks echo the blade gauges.
    for i in range(3):
        a=.242+.126*i
        p=eye(a,-.86,.015)
        q=wall(s,p[2]-.045,.158+i*.003,.050)
        r.sweep('brass',[p,mix(p,q,.62)+X*s*.008,q],[.011,.013,.002],b,.81,n=5)
    r.sweep('pitch',eye(np.linspace(.09,.99,22),.88,.018),.014,b,n=6)

def deck_drop(x,z):
    # The oarsman's well between the beams is recessed a palm width.
    breadth=CUT(z)[...,0]
    return .057*(1.-smooth((abs(x)/breadth-.705)/.282))*(
        1.-smooth((abs(z+.093)-.085)/.189))

def deck(r):
    b='keel'
    for bottom in (True,False):
        t,z=np.meshgrid([-1.,-.70,0.,.70,1.],np.linspace(SECTIONS[0,0],SECTIONS[-1,0],36))
        side=wall(1,z,0. if bottom else .995)
        p=vec(side[:,:,0]*t,side[:,:,1]-.006,z)
        if not bottom:p[:,:,1]-=deck_drop(p[:,:,0],z)
        r.net('elm',p,b,.75,uv=np.stack((t*.77,1.-z),-1),wrap=False,reverse=not bottom)
    for i,m in enumerate(np.linspace(-.89,.90,11)):
        # Staggered deck planks between the thwarts.
        u,v=grid(5,2)
        z=m+(v-.5)*.154
        w,y,h=np.moveaxis(CUT(z),-1,0)
        p=vec((2*u-1.)*w,h+.008+.009*np.sin(pi*u),z)
        p[:,:,1]-=deck_drop(p[:,:,0],z)
        r.net('hemp' if i%3==0 else 'ash',p,b,.23-.067*(i%2),uv=np.stack((z,p[...,0]),-1),reverse=True,wrap=False)
    # Through-timber carrying both pins. Keep the leading faces below the
    # lowest moving inboard shaft during the raised feathered signal.
    for z,w,h in [(LOCK_Z,.91,.735),(-.562,.733,.81)]:
        p=[X*a+Y*(h+.01*(a/w)**2)+Z*z for a in np.linspace(-w,w,11)]
        r.sweep('elm',p,.095,b,.87,n=8,axis=Z,r2=.065,cap=True)
        for s in (-1,1):
            q=p[0 if s<0 else -1]
            r.stud('iron',b,q,X*s,.078,.025,10)
            r.stud('brass',b,q+X*.022*s,X*s,.042,.011,9)
            r.band('iron',b,q-X*.053*s,X,.106,.055,13,.9,.05)
            r.strand('hemp',b,q-X*.21*s,q-X*.157*s,.088,3,.011)
    # Sloped riding board. The figure emerges directly from this shrine.
    r.lathe('pitch',[[.77,.31,.251],[.814,.387,.36],[.875,.393,.346],[.926,.358,.327],
                     [1.031,.301,.28],[1.049,0,0]],b,22,.78,V(0,0,-.455))
    r.ring('brass',V(0,.907,-.455),.366,.324,.022,b,24)
    # Dark water-worn runners and a slightly lower brass shoe. The lowest
    # point is at floor level. Hull pitch recovers around this contact.
    line=np.array([[0,.574,-1.38],[0,.236,-1.118],[0,.089,-.784],[0,.052,-.34],
                   [0,.047,.021],[0,.054,.312],[0,.095,.683],[0,.177,.977],[0,.247,1.188]])
    r.sweep('elm',line,.176,b,.86,n=10,axis=X,r2=.042,cap=True)
    r.sweep('brass',line[2:7]-Y*.029,.128,b,.73,n=8,axis=X,r2=.018,cap=True)
    # Hooked and strapped transom with a carved saltwood knop.
    stem=curve([[0,.489,-1.278],[0,.746,-1.424],[0,1.292,-1.435],
                [0,1.524,-1.382],[0,1.635,-1.259],[0,1.590,-1.128]],19)
    r.sweep('elm',stem,.079,b,n=10,r2=.105,axis=X,cap=True)
    for s in (-1,1):
        r.sweep('brass',stem+X*.078*s,.014,b,n=6)
    r.oval('ash',stem[-1],[.091,.092,.083],b,11,7,.78)

def beak(r):
    b='keel'
    # Curved cutwater between the two bright eyes of the dromon.
    a=curve([[0,.211,1.017],[0,.348,1.228],[0,.71,1.254],
             [0,.993,1.238],[0,1.161,1.219],[0,1.259,1.104],[0,1.207,.995]],20)
    t=np.linspace(0,1,len(a))
    radius=.075+.025*np.sin(t*pi)
    r.sweep('elm',a,radius,b,.98,n=12,axis=X,r2=radius*.81,cap=True)
    for s in (-1,1):
        r.sweep('brass',a+(X*s)*radius[:,None]*.89,.015,b,n=6)
    r.sweep('ash',a[6:]+unit(np.cross(X,np.gradient(a[6:],axis=0)))*radius[6:,None]*.79,
            .013,b,.91,n=6)
    for i in (5,11,16):
        tang=unit(a[i+1]-a[i-1])
        r.band('iron',b,a[i],tang,radius[i]+.009,.072,12)
        r.band('brass',b,a[i]-.028*tang,tang,radius[i]+.012,.017,12)
    r.stud('brass',b,a[-1],-Z,.077,.029,11)
    # The tip of the sheathed water ram is also the pressure-wave origin.
    left=pointing(Z,Y)
    r.lathe('iron',[[-.50,.108,.091],[-.25,.138,.111],[-.092,.088,.077],
                    [-.058,.053,.048],[-.019,0,0]],b,12,.85,BOW,left)
    r.lathe('brass',[[-.154,.099,.089],[-.13,.113,.095],[-.08,.096,.073],
                     [-.023,.047,.048],[0,0,0]],b,14,.91,BOW,left)
    for s in (-1,1):
        r.sweep('brass',[[.238*s,.282,1.001],[.151*s,.298,1.192],[.100*s,.31,1.282],
                         [0,.31,1.39]],[.024,.024,.031,.003],b,.90,n=6)

def shoe(r,s):
    b='keel'
    # Riveted iron shoe folded under the hull. Distinct bent plates and a
    # broken band of sea deposit give the waterline an irregular silhouette.
    rng=np.random.default_rng(72+13*s)
    for j,(start,end) in enumerate(zip([-1.366,-.999,-.543,.045,.508,.896],
                                      [-.996,-.539,.049,.511,.903,1.153])):
        u,v=grid(6,8)
        t=start+(end-start)*v+.042*(u-.5)
        if j==5:t=np.minimum(t,1.19)
        brim=.216+.041*np.sin(t*6.+.28*s)+.014*np.cos(t*15.)+.008*np.sin(t*49.)
        height=u*brim
        lift=.027+.02*np.sin(pi*u)+.014*np.sin(pi*v)
        inset=lift-.046*(1.-smooth(u*12.))- .014*smooth((v-.78)*4.)
        tint=.31+.23*u+.10*np.cos(t*11.)
        r.net('iron',wall(s,t,height,inset),b,tint[...,None]*[.544,.79,.789],
              uv=np.stack((height,t),-1),wrap=False,reverse=s<0)
        edge=wall(s,t[:,-1],brim[:,-1],lift[:,-1]+.007)
        r.sweep('brass',edge,.018,b,[.37,.63,.57],n=6)
        for i in (1,6):
            q=wall(s,t[i,4],height[i,4],inset[i,4]+.006)
            n=unit(V(s,-.45,.11*t[i,4]))
            r.stud('brass',b,q,n,.024,.013,7,[.56,.89,.77])
    # Streaks of brine on bare timber near the pitched seams. These are
    # individually tapered over the planks and follow the global waterline.
    for j in range(42):
        z0=rng.uniform(-1.268,.96)
        w=rng.uniform(.059,.391)
        level=rng.choice([.282,.345,.439,.501,.626,.657,.703,.892])
        u,v=grid(1,6)
        t=z0+np.minimum(w,1.151-z0)*v
        width=rng.uniform(.004,.029)
        h=level+.006*np.sin(t*48+j*s)+.005*np.sin(t*17.)
        h+=width*(u-.5)*np.sin(pi*v)
        # Brown and pale scars over pitch above greenish chalk below.
        color=([.177,.285,.241] if level<.4 else [.255,.203,.139])
        if j%3==0:color=[.467,.465,.411]
        r.net('ash',wall(s,t,h,.0301),b,color,reverse=s<0,wrap=False)
    # Two dark flukes reinforce the cutwater and meet the projecting ram.
    arc=curve([[s*.392,.265,.653],[s*.311,.271,.842],[s*.213,.29,1.067],
               [s*.129,.326,1.243],[s*.109,.433,1.266],
               [s*.107,.62,1.265],[s*.092,.82,1.245]],16)
    r.sweep('iron',arc,.055,b,[.49,.57,.60],n=8,r2=.039,axis=X,cap=True)
    r.sweep('brass',arc+X*(s*.027)+Z*.019,.014,b,[.69,.80,.72],n=6)
    for i in (3,7,11,14):
        n=unit(V(.38*s,.16,.92))
        r.stud('brass',b,arc[i]+n*.03,n,.024,.012,7,[.817,.92,.86])
    # The upper strake has split around two nails. Longwood on either side
    # has silvered, leaving thin ash splinters over the darker pitch.
    for z0,h0 in [(-1.21,.887),(.195,.729),(.659,.894)]:
        t=np.linspace(0,1,11)
        z=z0+.241*t
        h=h0+.014*np.sin(t*2)+.004*np.cos(15*t)
        p=wall(s,z,h,.029)
        r.sweep('elm',p,.0065*np.sin(pi*t)+.001,b,.8,n=5)
        r.sweep('ash',p+Y*.007,.0021*np.sin(pi*t)+.0007,b,.42,n=5)

def hull(r):
    deck(r)
    beak(r)
    for k,s in SIDES:
        gallery(r,s)
        shoe(r,s)
