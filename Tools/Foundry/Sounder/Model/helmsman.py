"""The pilot grew out of the seat. His sleeves and coat conceal the joining wood."""
from marine import *

def hand(r,k,s):
    b='hand'+k
    c=r.pivots[b]
    elbow=r.pivots['lower'+k]
    frame=palm(s,bind(s)[:,1],elbow,c)
    def at(x,y,z):
        return c+vec(x*s,y,z)@frame.T
    # Broad metacarpals and raised pads. The ball of the palm and cuff
    # overlap at every wrist angle. The fingers turn under the cork grip.
    r.oval('ash',at(.038,0,.098),[.066,.108,.057],b,14,9,.805,frame)
    r.oval('ash',at(.002,-.052,.092),[.069,.059,.034],b,12,7,.79,frame)
    r.oval('ash',at(.026,.052,.098),[.058,.054,.05],b,10,6,.71,frame)
    # Index to little finger, narrower and more relaxed towards the heel.
    for j in range(4):
        y=-.078+.052*j
        size=[.0251,.026,.0246,.0213][j]
        path=curve([[.075,y*.92,.098],[.091,y,.056],
                      [.085,y+.003,.006],[.060,y+.004,-.043],
                      [.021,y+.008,-.076],[-.026,y+.006,-.074],
                      [-.061,y,-.046],[-.077,y-.002,-.012+j*.002]],17)
        path[:,1]+=.004*sin(j*1.41)
        p=at(*path.T)
        u=np.linspace(0,1,len(p))
        width=size*np.interp(u,[0,.16,.31,.55,.83,.95,1.],[1.12,1.10,.97,1.,.91,.81,.46])
        tint=.718+.154*np.sin(pi*u+.22)
        r.sweep('ash',p,width,b,tint[:,None],n=9,r2=width*1.085,axis=frame[:,1],cap=True)
        for i in (3,8,12):
            # A narrow, low-valued line at the flexion of each knuckle.
            r.band('ash',b,p[i],p[i+1]-p[i-1],width[i]*1.107,.0041,
                   n=11,tint=.47,relief=.004)
        r.oval('ash',p[2],[.029,size*.99,.026],b,8,5,.86,frame)
        r.oval('ash',at(-.094,y-.002,-.028),[.004,.013,.017],b,7,4,.65,frame)
        # Carved tendon running up to each knuckle.
        a=np.linspace(0,1,7)
        q=at(.091+.004*np.sin(a*pi)-.04*a*a,
             y*(.96-.31*a),.062+.079*a)
        r.sweep('ash',q,.009-.004*a,b,.79,n=5)
    # Opposed thumb, with a broad first joint and a nail passed over the
    # first two pads. The pommel beyond it is deliberately left visible.
    path=curve([[-.012,-.071,.114],[-.045,-.101,.078],[-.070,-.11,.029],
                [-.092,-.09,-.016],[-.092,-.059,-.053],[-.073,-.022,-.07]],14)
    width=np.interp(np.linspace(0,1,14),[0,.32,.60,.87,1.],[.047,.037,.035,.028,.018])
    r.sweep('ash',at(*path.T),width,b,.82,n=10,r2=width*.97,axis=frame[:,1],cap=True)
    r.oval('ash',at(-.101,-.04,-.074),[.006,.017,.022],b,8,5,.94,frame)
    # Chipped cuff of the waxed oilskin and the stitched heel of the hand.
    r.oval('ash',at(.017,0,.121),[.06,.075,.043],b,10,6,.62,frame)

def gathered(r,m,b,start,frame,shape,n,fold,shade=1.,phase=0.):
    profile=np.array(shape)
    t=profile[:,0,None]
    rad=profile[:,1,None]
    a=np.linspace(0,tau,n+1)[None,:]
    broad=np.sin(6.*a-.86*np.sin(t*7.)+phase)
    crease=np.cos(11*a+5.*t+.9*np.sin(2.*a+phase))
    q=fold*(broad+.48*crease+.71*np.sin(9*a+3.*t+.6*np.sin(t*14.)))
    ridge=np.sin(pi*(t-profile[0,0])/(profile[-1,0]-profile[0,0]))
    radius=rad*(1.+q*(.45+.55*ridge))
    h=t+(.002+ridge*.012)*np.sin(3.*a+.89*t)
    p=vec(np.sin(a)*radius,h,np.cos(a)*radius)@frame.T+start
    c=shade*(.86+.083*broad+.051*crease+.066*np.cos(t*37.+np.sin(a*3.)))
    r.net(m,p,b,c,uv=np.stack(np.broadcast_arrays(a*.143,1.-h),-1))

def sleeves(r,k,s):
    arm,leg,h='upper'+k,'lower'+k,'hand'+k
    a,m,g=[r.pivots[j] for j in (arm,leg,h)]
    u,v=unit(m-a),unit(g-m)
    axis=np.cross(u,v)
    upper,lower=pointing(u,axis),pointing(v,axis)
    r.oval('indigo',a,[.201,.197,.209],arm,16,9,.88,upper)
    r.oval('linen',m,[.129,.137,.128],leg,14,8,.67,lower)
    # A weathered sail underlayer is visible below the storm cape.
    gathered(r,'linen',arm,a,upper,
       [(-.039,.133),(.041,.181),(.139,.175),(.245,.157),(.287,.169),(.302,.173),
        (.313,.164),(.346,.155),(.381,.171),(.391,.174),(.411,.159),(.469,.148),
        (.509,.139),(.546,.158),(.559,.160),(.573,.145),(.613,.152),(.646,.133),
        (.688,.125),(.725,.111),(.759,.066)],30,.042,.789,1.49*s)
    gathered(r,'indigo',arm,a,upper,
       [(-.077,.159),(-.034,.189),(.051,.210),(.143,.207),(.176,.192),(.206,.192),
        (.259,.203),(.278,.206),(.292,.192),(.2921,.167)],28,.038,.925,.45*s)
    for off,rad,w,matt in [(.222,.209,.059,'hemp'),(.244,.216,.014,'brass'),
                          (.617,.161,.029,'madder'),(.65,.15,.039,'madder')]:
        r.band(matt,arm,a+u*off,u,rad,w,18,tint=.81,relief=.017)
    # A white welt curls at the shoulder, with a stud folded under the brooch.
    q=unit(X*s-u*np.dot(X*s,u))
    r.stud('iron',arm,a+q*.202+u*.073,q,.079,.027,12,.89)
    r.stud('brass',arm,a+q*.225+u*.073,q,.056,.021,11)
    r.stud('madder',arm,a+q*.244+u*.073,q,.031,.012,10)
    # Rolled sleeve, a wooden forearm and a tar leather wrist guard.
    gathered(r,'linen',leg,m,lower,
        [(-.051,.102),(.025,.128),(.090,.151),(.15,.152),(.162,.147),(.178,.131),
         (.193,.148),(.216,.147),(.228,.136),(.237,.146),(.27,.149),(.29,.122),(.294,.092)],
        26,.029,.85,s*.95)
    r.lathe('ash',[[.158,.102],[.228,.116],[.319,.115],[.386,.098],[.486,.082],
                   [.554,.069],[.59,.058],[.62,.043],[.631,.032],[.646,.008],[.648,0]],
                   leg,16,.71,m,lower,uvscale=(.58,.83))
    r.lathe('pitch',[[.329,.108],[.352,.119],[.425,.107],[.479,.096],[.508,.09],[.529,.077]],
                leg,18,.99,m,lower)
    for at,radius,width,mat in [(.328,.119,.022,'madder'),(.36,.123,.029,'brass'),
                                 (.463,.103,.021,'hemp'),(.495,.100,.044,'madder'),
                                 (.515,.099,.014,'brass')]:
        r.band(mat,leg,m+v*at,v,radius,width,18,.93,.014)
    r.strand('hemp',leg,m+v*.386,m+v*.45,.1095,2.,.007,tint=.84)
    # Bronze hook stitching fixes the hand's carved grain to the cuff.
    for theta in (.14,2.14,4.14):
        for d in (0,.155):
            n=lower@polar(theta+d)
            p=m+v*(.398+.021*d)+n*.113
            r.stud('brass',leg,p,n,.012,.006,7,.87)

TORSO=np.array([[.832,.263,.199,-.447],[.934,.284,.242,-.448],
     [1.107,.297,.232,-.463],[1.276,.280,.226,-.468],
     [1.455,.323,.232,-.487],[1.658,.403,.289,-.495],
     [1.832,.459,.319,-.489],[1.973,.482,.314,-.481],
     [2.066,.474,.283,-.471],[2.124,.405,.263,-.460],
     [2.173,.307,.230,-.460],[2.229,.229,.195,-.46]])
FORM=PchipInterpolator(TORSO[:,0],TORSO[:,1:])

def coat(a,y,h=0.):
    x,z,shift=np.moveaxis(FORM(y),-1,0)
    fold=.012*np.sin(9*a+4*y+.32*np.sin(y*9))+.009*np.sin(13*a+1.8*np.sin(y*3))
    return vec(np.sin(a)*(x+h+fold),y,np.cos(a)*(z+h+fold)+shift)

def torso(r):
    b='pilot'
    u,v=grid(52,23)
    a=tau*u
    y=.838+1.391*v+.017*np.sin(a*3.)*np.sin(pi*v)
    r.net('indigo',coat(a,y),b,.824+.107*np.sin(9*a+4*y+.38*np.sin(y*9)),
          uv=np.stack((u*2.,1.-y),-1))
    r.lathe('ash',[[2.081,.181,.173],[2.16,.158,.155],
                    [2.241,.166,.16],[2.352,.159,.149]],b,22,.655,V(0,0,-.46))
    # Two full front panels and all their sewn edges use the same sampled
    # pleats. Their width narrows visibly as it approaches the sash.
    for s in (-1,1):
        u,v=grid(9,22)
        y=1.25+.917*v
        a=s*(.044+.048*v+.76*u-.21*u*v+.047*np.sin(4*y))
        p=coat(a,y,.016+np.sin(pi*u)*.011)
        r.net('linen',p,b,.84+.083*np.cos(2*a*7.),uv=np.stack((a*.44,1.-y),-1),
              wrap=False,reverse=s<0)
        for i,m in [(0,'hemp'),(-1,'brass')]:
            r.sweep(m,p[:,i]+Z*.005,.010,b,.84,n=6)
        a=s*(.279+.17*v)
        y=1.257+.797*v
        p=coat(a+.060*(2*u-1.),y,.034)
        r.net('madder',p,b,.93,wrap=False,reverse=s<0)
    # Flared storm cape, with a padded collar and a narrow ochre welt.
    r.lathe('indigo',[[2.073,.341,.255],[2.122,.390,.281],[2.185,.327,.281],
                      [2.216,.287,.255],[2.244,.284,.251],[2.259,.272,.245],
                      [2.248,.188,.182]],b,30,.893,V(0,0,-.46))
    r.ring('hemp',V(0,2.237,-.46),.285,.254,.014,b,27)
    r.ring('linen',V(0,2.214,-.46),.297,.267,.011,b,29)
    # Sailor's neckerchief wraps down to the heavy stamped clasp.
    def shrug(a,t,d=0):
        base=1.79+.108*np.sin(a)**2-.046*np.cos(a)
        h=base+(2.22-base)*t
        outer=.065-.027*t+.036*np.sin(t*pi)
        return coat(a,h,d+outer)
    a,v=grid(54,12)
    # Split the front of the mantle open to show the undercoat.
    a=.285+.24*(1.-v)+(tau-.570-.48*(1.-v))*a
    p=shrug(a,v)
    r.net('indigo',p,b,.859+.101*np.sin(10.*a+5.*v),uv=np.stack((a*.454,.5-.62*v),-1),wrap=False)
    for i in (0,-1):
        for m,rad,delta in [('hemp',.018,.010),('linen',.009,.033)]:
            q=p[:,i]+unit((p[:,i]-V(0,1.94,-.48))*V(1,0,1))*delta
            r.sweep(m,q,rad,b,.81,n=7)
    r.sweep('hemp',p[0],.021,b,.83,n=7)
    r.sweep('linen',p[1]+Z*.001,.01,b,.81,n=5)
    # Strapped sash and its loose, woven ends.
    for m,lo,hi,d,shade in [('madder',1.181,1.417,.05,.87),('hemp',1.199,1.239,.065,.83),
                            ('hemp',1.344,1.393,.067,.7),('pitch',1.252,1.329,.068,.83)]:
        u,v=grid(41,4)
        y=lo+(hi-lo)*v+.031*np.sin(tau*u+1.25)
        q=coat(u*tau,y,d+.008*np.sin(v*pi))
        r.net(m,q,b,shade,uv=np.stack((u*1.55,.76-y),-1))
        if m=='madder':
            # Hem the sash into the coat so its rim stays closed overhead.
            for ix in (0,-1):
                ribbon=np.stack((q[ix],coat(u[ix]*tau,y[ix],-.005)))
                r.net(m,ribbon,b,.65,reverse=ix==0)
    for n in (-1.,1.):
        t=np.linspace(0,1,20)
        q=coat(n*(.196+.879*t),1.941+.105*t-.121*np.sin(pi*t),.108)
        r.sweep('hemp',q,.016,b,.81,n=7)
    # The oculus on the pilot is a dark enamel wind rose, not a third lamp.
    c=V(0,1.906,-.119)
    r.sweep('pitch',[c-.069*Z,c+.031*Z],.102,b,.88,n=15,cap=True)
    r.stud('iron',b,c,Z,.133,.042,20)
    r.stud('brass',b,c+.035*Z,Z,.112,.032,19)
    r.stud('indigo',b,c+.059*Z,Z,.089,.017,18)
    for j in range(8):
        a=j*pi/4
        d=V(sin(a),cos(a),0)
        length=.089 if j%2==0 else .065
        r.sweep('brass',[c+.076*Z+.018*d,c+.074*Z+length*d],[.017,.002],b,.95,n=5)
    r.stud('brass',b,c+.077*Z,Z,.033,.016,12)
    r.stud('madder',b,c+.09*Z,Z,.02,.011,9)
    # An iron ring and two short ends of knotted red silk at the belt.
    c=V(.08,1.306,-.165)
    r.ring('brass',c,.079,.079,.018,b,19,6,rotation=rx(90))
    knot=curve([[.065,1.277,-.223],[.081,1.354,-.18],[.101,1.322,-.114],
                [.167,1.264,-.136],[.137,1.237,-.171],[.096,1.277,-.114]],14)
    r.sweep('madder',knot,.032,b,.91,n=8,axis=X,r2=.038,cap=True)
    r.sweep('hemp',knot+Z*.034,.0045,b,.79,n=5)
    for j in range(2):
        u,v=grid(4,12)
        x=(u-.5)*(.094-.023*v)+.061*j+.078+.056*np.sin(4*v+.79*j)
        y=1.31-v*(.371-.062*j)+.021*np.sin(u*pi)*v
        z=-.130+.016*j+.022*np.sin(pi*v)+.033*np.sin(u*pi)*v
        r.net('madder',vec(x,y,z),b,.86,reverse=True,wrap=False)
    # A stepped back panel settles against the stern in the recovery.
    u,v=grid(29,16)
    t=2.*u-1.
    width=.364+.086*np.sin(v*pi)
    y=1.013+v*.991+.075*(1.-v)*np.abs(t)+.033*np.sin(11.*t)*(1.-v)
    z=-.887+.149*t*t+.045*np.cos(v*pi*2)+.032*np.sin(12*t+2.*v)+.149*smooth((v-.67)*4)
    q=vec(t*width,y,z)
    w=.95*(1.-smooth((v-.76)*5.))
    r.net('indigo',q,{'mantle':w,b:1.-w},.87+.096*np.sin(t*12.),reverse=True,wrap=False)
    for i in (1,3,6,22,25,27):
        sl=np.s_[:,i:i+2]
        r.net('linen' if i in (3,25) else 'hemp',q[sl]-Z*.004,
              {'mantle':w[sl],b:1.-w[sl]},.83,reverse=True,wrap=False)
