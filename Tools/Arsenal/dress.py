"""Cut the playable outfits and bake them into the existing named skeletons.

Each silhouette is fitted to its donor body in metres. All pieces except
the tier-specific fittings remain on the body through every equipment swap.
"""
import argparse
from scipy.interpolate import PchipInterpolator
from tailor import *
from lamellar import niketas
from apothecary import irene, yusuf

def rear_drape(g,lines,mat,*,pleat=.026,trim='trim:b86b4c',asym=0.,hem=.019,split=False):
    # Each pattern line = y, width radius, centre back z, edge z, centre x.
    y,w,b,f,x=np.asarray(lines).T
    u=np.linspace(-1,1,65)
    v=(y-y[0])/(y[-1]-y[0])
    s=u[None,:]
    t=v[:,None]
    wave=(.5*np.sin(18.3*s+3*t)+.25*np.sin(28.1*s-1.7*t)+.19*np.cos(12*s-3*t)+
          .11*np.cos(54*s+1.6*t))
    if g.kind=='martim':
        # Tension runs diagonally toward the shield-side pin. Leave the
        # centre broad and quiet, with one softer gather at the free edge.
        wave=(.43*np.sin(9.5*s-3.8*t+.5)+.31*np.sin(17.5*s+1.8*t)
              +.19*np.cos(25.7*s-1.6*t)+.106*np.sin(42.2*s+1.7*t))
        wave*=1.19-.48*ramp(t,.42,.87)
    r=wave*pleat*(1.28-.48*t)
    ax=np.sin(1.37*s)/np.sin(1.37)
    depth=1.-np.cos(s*1.47)
    depth/=1.-np.cos(1.47)
    p=vec(x[:,None]+(w[:,None]+r)*ax,
          y[:,None]+(1.-t)**3*(.06*s*s+asym*s+.008*wave),
          b[:,None]+(f-b)[:,None]*depth-r)
    if g.kind=='martim':
        # The inner edge lies over his spine. It must stay behind the shirt
        # across the shoulder turn instead of curling around the empty side.
        p[...,0]=x[:,None]+(w[:,None]+.105*r)*(.57*ax+.43*s)
        p[...,2]-=.072*ramp(-s,.00,.89)*depth*ramp(y[:,None],1.53,1.44)
        p[...,2]-=.012*ramp(s,.3,.93)*ramp(y[:,None],1.50,1.36)
        # Tuck the free edge over the belt where the butt of the spear
        # brushes past, and end the pinched collar short of the shield rim.
        tuck=ramp(-s,.56,.98)*np.exp(-((y[:,None]-1.090)/.144)**2)
        collar=ramp(s,-.18,.91)*ramp(y[:,None],1.423,1.494)
        p[...,0]+=.016*tuck-.039*collar
        p[...,2]+=.066*tuck-.036*collar
        p[...,1]+=(.012*np.sin(5.6*s-.2)-.021*s*s+.006*wave)*(1.-t)**3
    with g.frame(bone=g.mantle):
        shade=(.97+.19*wave)*(.99-.23*t)*(.86+.12*abs(s))
        if g.kind=='martim':
            shade=(.98+.18*wave)*(.98-.16*t)*(.90+.09*abs(s))
        pieces=[(0,slice(None))] if not split else [(-1,slice(0,33)),(1,slice(32,65))]
        for side,sl in pieces:
            cloth=p[:,sl].copy()
            a=s[:,sl]
            if split:
                # Two separately bound tails splay from a single back seam.
                # The front knee and the trailing boot remain legible during
                # Keel Splitter, even from a shallow chase-camera angle.
                fan=ramp(y[:,None],1.02,.65)
                opening=fan*(1.-np.abs(a))**1.7
                cloth[...,0]+=side*.096*opening
                cloth[...,2]-=.029*opening+.016*fan
                cloth[...,1]+=fan*(.095*(abs(a)-.45)**2+.073*opening+.036*abs(a))
                edge=cloth[:,0 if side>0 else -1]
                count=np.count_nonzero(y<1.04)+1
                selvedge=edge[:count]
                g.tube(selvedge,.0062,'hide:562e23',6)
                g.tube(selvedge-.005*Z,.0026,trim,5)
            banded_panels(g,cloth,mat,shade[:,sl],repeat=2 if split else 4,vertical=2,reverse=True)
            for edge in (cloth[:,0],cloth[:,-1]):
                g.tube(edge,.0035,mat,5)
            # A woven border and its turned-up underside are actual strips.
            edge0=cloth[0]
            edge1=edge0+Y*hem
            towards=unit(vec(np.sin(1.37*u[sl]),0.,-np.cos(1.37*u[sl])))
            border=np.stack([edge0,edge0+.003*Y,edge1-.002*Y,edge1],0)+towards*.002
            banded_panels(g,border,trim,np.array([.49,.81,.94,.70])[:,None],repeat=4 if split else 8,reverse=True)
            g.tube(edge0,.003,mat,5)
            g.tube(edge1+.007*Y,.0016,trim,4)
            if g.kind=='martim':
                folded_mantle(g,cloth,mat,trim)
    return p

def folded_mantle(g,p,cloth,trim):
    # Pick the fold and binding directly from the cut panel so both retain
    # the same profile and skin weights across the back on a twist.
    u=np.linspace(-1,1,p.shape[1])
    n=unit(np.cross(np.gradient(p,axis=0),np.gradient(p,axis=1)))
    def row(v,stand):
        h=np.broadcast_to(v,u.shape)
        i=np.floor(h).astype(int)
        i=np.clip(i,0,len(p)-2)
        j=np.arange(len(u))
        f=(h-i)[:,None]
        q=p[i,j]*(1-f)+p[i+1,j]*f
        return q+stand*unit(n[i,j]*(1-f)+n[i+1,j]*f)
    lip=1.382+.073*u-.016*(1.-u*u)
    def line(d,r):
        idx=[np.interp(h+d,p[:,j,1],np.arange(len(p))) for j,h in enumerate(lip)]
        return row(idx,r)
    seam=np.stack([line(a,b) for a,b in
        ((0.,.002),(.004,.010),(.011,.016),(.023,.012),(.037,.006),(.049,.002))])
    banded_panels(g,seam,cloth,np.array([.47,.84,1.14,1.07,.93,.83])[:,None],repeat=4,reverse=True)
    braid=np.stack([line(a,b) for a,b in ((.004,.011),(.007,.015),(.010,.017))])
    banded_panels(g,braid,trim,np.array([.68,1.14,.79])[:,None],repeat=10,reverse=True)
    g.tube(line(-.001,.002),.0023,'hide:552f20',5)
    g.tube(row(.984,.0018),.0017,trim,5)

def shoulder_panel(g,sgn,lines,mat,trim,*,amount=.02,arm=False):
    # Drape a fan from the clasp over the shoulder and down its outer seam.
    # The first and second point in each line are its upper and lower bounds.
    a,b=np.moveaxis(np.asarray(lines),1,0)
    t=np.linspace(0,1,19)
    along=np.linspace(0,1,len(a))
    v=np.linspace(0,1,19)
    top=PchipInterpolator(along,a)(t)
    bottom=PchipInterpolator(along,b)(t)
    u=t[None,:]
    f=v[:,None]
    p=mix(bottom[None,:,:],top[None,:,:],f)
    folds=np.sin(f*TAU*2.48+.75*u+.4*np.sin(3*u))*.59+.4*np.sin(f*TAU*4.1-.7*u)
    drape=amount*(folds-.14)*np.sin(u*2.3+.17)
    out=unit(vec(sgn*ramp(u,.21,.80),.25*f,ramp(u,.85,.28)-ramp(u,.76,1.)*.65))
    p+=out*drape[...,None]
    if g.kind=='martim':
        p[...,1]-=.012*ramp(f,.5,1.)*ramp(u,.11,.53)
    def hinged(p):
        x,y,z=p.T
        f=.9*ramp(abs(x),.128,.243)*ramp(y,g.shoulder+.071,g.shoulder-.084)
        c=ramp(abs(x),.09,.205)*.18
        side='l' if sgn>0 else 'r'
        return group_weights(g.rig,{'spine_03':(1-f)*(1-c),
                     'clavicle_'+side:(1-f)*c,'upperarm_'+side:f})
    with g.frame(bone=hinged if arm else g.mantle):
        banded_panels(g,p,mat,(.89+.14*folds),repeat=2,reverse=sgn<0)
        g.tube(p[0],.0037,mat,5)
        g.tube(p[0]*.94+p[1]*.06+out[0]*.0037,.0016,trim,4)
        g.tube(p[-1],.0035,mat,5)
    return p

def fur(g,side):
    # A tapered roll establishes the mass, layered tufts break its silhouette.
    rng=np.random.default_rng(8361+side)
    control=np.array([[.025,1.385,-.086,.019],[.084,1.390,-.088,.035],
                      [.184,1.386,-.063,.042],[.235,1.381,-.045,.042],
                      [.242,1.377,.048,.044],[.215,1.367,.112,.038],
                      [.17,1.371,.129,.030],[.113,1.360,.141,.026],[.075,1.342,.157,.008]])
    control[:,0]*=side
    fun=PchipInterpolator(np.arange(len(control)),control)
    t=np.linspace(0,len(control)-1,43)
    rows=fun(t)
    with g.frame(bone=g.mantle):
        g.tube(rows[:,:3],rows[:,3],'fur:2c2524',14)
        # Fine swept fibres, grouped at the roots. Use the normals of the
        # underlying roll. Independent face normals made the slim tips flash
        # like metal as a fighter turned under a point light.
        for color,count,width,reach in [('302925',750,.00205,.037),('382f2a',580,.00097,.046),
                                       ('433d38',320,.00059,.052),('282425',540,.00102,.039)]:
            v=rng.uniform(.09,len(control)-1.08,count)
            point=fun(v)
            tangent=unit(fun(v+.03)[:,:3]-fun(v-.03)[:,:3])
            u=unit(np.cross(tangent,Y));w=np.cross(u,tangent)
            ang=rng.uniform(-2.45,2.45,(count,1))
            outward=unit(np.sin(ang)*u+np.cos(ang)*w)
            flow=unit(.55*tangent+X*side*.47-.80*Y+.18*outward+rng.normal(0,.11,(count,3)))
            flow=unit(flow-outward*np.minimum(0.,np.sum(flow*outward,axis=-1,keepdims=True))+.26*outward)
            center=point[:,:3]+point[:,3,None]*.91*outward
            end=center+flow*reach*rng.uniform(.65,1.25,(count,1))
            sidevec=unit(np.cross(flow,outward))*rng.uniform(.47,1.21,(count,1))*width
            mid=(center+end)*.5+outward*rng.uniform(.003,.008,(count,1))
            p=np.stack([center-sidevec,center+sidevec,mid-.59*sidevec,mid+.59*sidevec,end],1)
            n=np.repeat(unit(outward+rng.normal(0.,.11,(count,3)))[:,None],5,axis=1)
            f=np.array([[0,1,2],[1,3,2],[2,3,4]])[None]+np.arange(count)[:,None,None]*5
            uv=np.broadcast_to([[.42,.98],[.58,.98],[.453,.48],[.546,.48],[.5,.0]],(count,5,2))
            lum=rng.uniform(.66,1.26,(count,1))*[.50,.5,.96,.96,1.23]
            g.add(p,uv.reshape(-1,2),f,'fur:'+color,lum,normal=n)

def ragna(g):
    # Northern cut. Padded wool sleeves and mail skirt under a cropped mantle.
    steel='mail:b7ada2'
    g.torso(steel,.007,True)
    g.skirts([
        (.470,.282,-.184,.232),(.49,.281,-.18,.228),(.53,.280,-.178,.223),
        (.58,.276,-.175,.21),(.636,.250,-.168,.193),(.69,.235,-.163,.19),
        (.76,.226,-.155,.184),(.812,.208,-.151,.178),(.875,.191,-.138,.165),
        (.916,.183,-.127,.154),(.952,.164,-.119,.138)],'cloth:7a2523','trim:ad5f42',.015)
    # The mail is lapped over the wool. Four UV islands give 14 mm links.
    mail=[
        (.638,.267,-.184,.211),(.654,.268,-.183,.210),(.675,.263,-.183,.207),
        (.704,.254,-.178,.202),(.75,.244,-.17,.196),(.80,.229,-.159,.191),
        (.85,.215,-.157,.183),(.888,.205,-.15,.18),(.922,.194,-.141,.17),
        (.942,.184,-.133,.153),(.961,.169,-.125,.146)]
    with g.frame(bone=g.skirt):
        coat=g.panel(mail,steel,segments=72,repeat=4,vertical=1,pleat=.012,
                     shade=[.66,.94,1.,1.,1.,1.,1.,1.,.84,.57,.43])
        g.tube(coat[0,:-1],.004,'iron:696057',6,closed=True)
        for j in range(56):
            a=j*np.pi/28
            with g.frame(ellipse(mail[0],a,pleat=.012),ry(np.rad2deg(a))@rx(90)):
                g.wire(0,.007,.00145,'iron:9c9685',7,4,oval=(1.,1.16))
    g.belt(.069,material='hide:4b3125',buckle='bronze:ca9959',extra=.019,fall=.007)
    with g.frame(bone=g.skirt):
        points=[[-.038,.966,.180],[-.027,.932,.199],[-.014,.898,.207],[-.008,.858,.212],
                [.001,.805,.216],[.014,.761,.213],[.009,.713,.219],[.012,.687,.227],[.016,.667,.224]]
        ribbon(g,points,[.042]*7+[.037,.006],'hide:573827',pipe='hide:815338')
        disc(g,[.013,.699,.230],.011,metal='bronze:bd8b4c',stone='hide:3a241b',pins=0,detail=False)
    for side in ('l','r'):
        g.sleeves(side,steel,cuff=OX,mail=True,volume=.99,cap='cloth:752120')
        g.greaves(side,leggings=True,high=False,leather='quilt:5b4839',trim='hide:886f56')
        g.bracer(side,leather='hide:4b3024',metal='bronze:916644')
    rear_drape(g,[
        (.627,.278,-.264,-.105,0),(.661,.277,-.253,-.102,0),
        (.706,.272,-.237,-.099,0),(.755,.268,-.222,-.094,0),
        (.802,.265,-.212,-.086,0),(.858,.263,-.200,-.071,0),
        (.909,.262,-.19,-.062,0),(.969,.263,-.184,-.040,0),
        (1.038,.265,-.186,.006,0),(1.12,.263,-.193,.003,0),(1.194,.272,-.195,.012,0),
        (1.263,.291,-.182,.026,0),(1.322,.287,-.167,.036,0),(1.35,.267,-.146,.03,0),
        (1.375,.223,-.113,.021,0),(1.389,.137,-.097,.002,0),(1.391,.07,-.071,.003,0)
    ],'cloth:822726',trim='trim:c58851',pleat=.028,hem=.022,split=True)
    # The two fronts cross on the wearer's left, under a silver-gilt fibula.
    shoulder_panel(g,-1,[
        [[.079,1.342,.160],[.076,1.301,.178]],
        [[-.04,1.333,.177],[-.012,1.246,.220]],
        [[-.134,1.356,.151],[-.089,1.215,.205]],
        [[-.207,1.358,.121],[-.185,1.181,.164]],
        [[-.272,1.323,.082],[-.281,1.161,.128]],
        [[-.276,1.29,-.024],[-.331,1.177,.052]],
        [[-.232,1.30,-.076],[-.285,1.188,-.079]]
    ],'cloth:77211f','trim:bf7047',amount=.019,arm=True)
    shoulder_panel(g,1,[
        [[.061,1.342,.161],[.067,1.305,.172]],
        [[.121,1.357,.146],[.141,1.236,.184]],
        [[.191,1.359,.118],[.192,1.189,.159]],
        [[.253,1.334,.089],[.271,1.16,.133]],
        [[.281,1.308,.039],[.320,1.162,.077]],
        [[.269,1.294,-.040],[.317,1.178,-.022]],
        [[.225,1.314,-.081],[.259,1.193,-.072]]
    ],'cloth:77211f','trim:bf7047',amount=.016,arm=True)
    for side in (-1,1):fur(g,side)
    with g.frame(bone='spine_03'):
        disc(g,[.078,1.323,.176],.0395,ry(11)@rx(-13),'brass:c3985d','bronze:865939')
    g.tints={'Hose':[.38,.29,.2],'Cobbler':[.61,.51,.44]}

def martim(g):
    # Faded watch-cloak pinned on the shield shoulder. The free shoulder,
    # old mending, utility belt, round shield and spear remain unobstructed.
    cloth='quilt:593e33'
    edging='trim:b88f52'
    rear_drape(g,[
        (.710,.233,-.279,-.192,.062),(.742,.231,-.276,-.189,.062),
        (.818,.225,-.244,-.174,.061),(.92,.219,-.211,-.147,.058),
        (.994,.211,-.193,-.134,.057),(1.060,.209,-.189,-.126,.056),
        (1.142,.208,-.184,-.122,.056),(1.239,.204,-.184,-.104,.058),
        (1.327,.200,-.179,-.095,.060),(1.394,.190,-.165,-.075,.064),
        (1.428,.184,-.144,-.067,.069),(1.466,.162,-.114,-.047,.077),
        (1.492,.117,-.084,-.020,.093),(1.510,.073,-.054,.011,.109)
    ],cloth,trim=edging,pleat=.026,asym=-.05,hem=.022)
    shoulder_panel(g,1,[
        [[.094,1.411,.174],[.087,1.369,.200]],
        [[.113,1.466,.155],[.124,1.319,.214]],
        [[.139,1.507,.107],[.193,1.270,.217]],
        [[.159,1.518,.037],[.267,1.258,.189]],
        [[.183,1.509,-.027],[.323,1.273,.154]],
        [[.192,1.475,-.080],[.36,1.279,.026]],
        [[.178,1.458,-.105],[.259,1.281,-.068]],
        [[.143,1.451,-.118],[.178,1.274,-.099]]],
        cloth,edging,amount=.024,arm=True)
    with g.frame(bone='spine_03'):
        disc(g,[.103,1.397,.190],.031,ry(17)@rx(-18),metal='bronze:c19859',stone='gem:813829')
        strap=[[-.09,1.451,.131],[-.054,1.421,.175],[.007,1.396,.204],
               [.056,1.390,.204],[.106,1.397,.184]]
        ribbon(g,strap,.013,'hide:473729',depth=.0022)
        g.pearl(strap[0],[.010,.011,.009],GOLD,7,5)

PATTERNS={'varangian':ragna,'spatharios':niketas,'melodos':irene,'alchemist':yusuf,'martim':martim}

def make(kind,work=False):
    g=Tailor(kind)
    PATTERNS[kind](g)
    if work:
        print(kind,g.save(HERE/'work'/kind/'dress.glb',g.rig))
    else:
        g.finish()

if __name__=='__main__':
    ap=argparse.ArgumentParser()
    ap.add_argument('--work',action='store_true',help='Preview the cut without changing staged gear.')
    ap.add_argument('kinds',nargs='*')
    args=ap.parse_args()
    for k in args.kinds or list(PATTERNS):make(k,work=args.work)
