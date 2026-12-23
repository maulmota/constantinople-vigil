"""A long-handled field mattock rebuilt for the siege. +Y shaft, +Z adze."""
from armswork import *

TIP=vec3(0,1.174,.269)
BUTT=vec3(0,-.172,0)
PEAK=vec3(0,1.140,-.218)
SPAN=.433

def haft(g):
    silhouette=[(-.166,.0135),(-.146,.019),(-.119,.019),(-.105,.015),
                (-.086,.014),(.108,.014),(.173,.0172),(.250,.015),(.306,.0146),
                (.560,.0146),(.636,.0175),(.742,.018),(.854,.017),(.939,.018),
                (1.071,.0215),(1.18,.022),(1.257,.023),(1.279,.018)]
    # Work the grain to length in three islands. The seams sit beneath the
    # bronze band and the rear guard, well clear of polished bare areas.
    for start,stop in ((0,6),(6,10),(10,len(silhouette)-1)):
        g.turn(silhouette[start:stop+1],'olive_wood',24,oval=(1.,1.045))
    g.grip(-.103,.126,.01685,'hide:562c1f','rope:ac7144',turns=11)
    g.grip(.262,.599,.0165,'hide:703929','rope:ad7952',turns=16)
    g.turn([(-.172,0),(-.172,.013),(-.167,.021),(-.156,.023),(-.111,.023),(-.105,.018)],GUN,16)
    g.wire(-.147,.022,.0018,GOLD,16)
    for h in (.157,.226,.624,.676):
        g.band(h,.0183,.019,RED,16)
        g.band(h+.004,.019,.0037,GOLD,16)
    # Two riveted langets extend down the shaft where a returned cut lands.
    g.turn([(.923,.017),(.942,.021),(.956,.022),(1.135,.024),(1.171,.031),
            (1.179,.035),(1.246,.035),(1.257,.027),(1.281,.023)],STEEL,16,oval=(1.,1.16))
    for s in (-1,1):
        p=vec([.019*s,.020*s,.022*s,.024*s,.025*s],[.826,.881,.937,1.06,1.157],0.)
        g.tube(p,[.002,.006,.009,.011,.013],GUN,7)
        for q in p[1:-1]:g.nail(q+X*s*.006,X*s,.0049,GOLD,7)
    g.grip(.985,1.109,.026,'hide:46291b','rope:9b653d',9)
    for y,rad,w,m in [(.959,.028,.012,'iron'),(1.126,.029,.023,GUN),(1.141,.031,.007,GOLD),
                        (1.162,.038,.022,OX),(1.269,.033,.018,OX)]:
        g.band(y,rad,w,m,16,oval=(1,1.09))
    g.turn([(1.270,.023),(1.275,.025),(1.278,.024),(1.282,0)],'wood:946039',16)
    g.block([0,1.282,0],[.010,.005,.033],STEEL,ry(31),.001)

def head(g):
    # Wide transverse hoe and long reverse pick. Changes in both thickness
    # and width remain visible in profile, including the sharpened lip.
    def broad(u,t,d):
        width=.027+.027*u+.084*u**3.35
        x=width*t
        y=1.213+.036*np.sin(pi*u)-.039*u*u+.009*t*t*u
        z=.018+(.251-.034*t*t)*u
        crown=.014*(1.-u**2)+.022*(1.-u)**3+.0054*np.cos(t*pi*.82)*(1-u)
        thickness=.0007+crown*(1.-.19*np.abs(t))
        return vec(x,y+d*thickness,z)
    for d in (-1,1):
        for lo,hi,col,steps in [(0.,.82,'hammered_steel',18),(.82,.876,GUN,2),
                                 (.876,.976,'brushed:bfc2bd',5),(.976,1.,'edge',2)]:
            a,b=grid(22,steps)
            u=lo+(hi-lo)*b
            q=broad(u,a*2.-1,d)
            lum=.91+.09*np.cos(a*3.*pi+.2)-.11*(b-.5)**2
            uv=np.stack([b,.5+q[:,:,0]/.265],-1)
            g.grid(q,col,lum,reverse=d>0,uv=uv)
        for s in (-1,1):
            u=np.linspace(.08,.805,16)
            g.tube(broad(u,s*.786,d)+Y*(.0007*d),.00155,'bronze:c49253',5)
    # Two sides and the thin folded silver cutting edge.
    for s in (-1,1):
        u=np.linspace(0,1,29)
        g.grid(np.stack((broad(u,s,-1),broad(u,s,1))),STEEL,reverse=s>0)
    t=np.linspace(-1,1,23)
    g.grid(np.stack((broad(1.,t,-1),broad(1.,t,1))),RIM)
    # Draw a carburised reverse pick to a subtly downturned point. A pair
    # of raised flutes lead back to the octagonal socket.
    a=np.linspace(0,TAU,9)[None,:]
    u=np.linspace(0,1,18)[:,None]
    radius=(.029*(1.-u)**.68+.004*(1.-u))
    x=radius*np.sin(a)
    y=1.214+.0082*np.sin(pi*u)-.074*u*u+np.cos(a)*radius*1.114
    z=-.014-.204*u
    g.grid(vec(x,y,z),'hammered_steel',.935,closed=True,uv=np.stack(np.broadcast_arrays(u,.12+.76*a/TAU),-1))
    for s in (-1,1):
        u=np.linspace(.07,.82,14)
        q=vec(s*(.029*(1.-u)**.68+.004*(1.-u)),1.214+.0082*np.sin(pi*u)-.074*u*u,-.014-.204*u)
        g.tube(q,.0018,'brushed:c4b497',5)
    # Inscribed cheeks. The two side faces carry the same reading order
    # when approached from the outside of the tool.
    for s in (-1,1):
        g.block([s*.029,1.216,.009],[.018,.077,.139],GUN)
        g.block([s*.035,1.216,.012],[.008,.055,.131],OX)
        u,v=grid(16,4)
        p=vec(s*.0398,1.216+.030*(v-.5),.012-s*(.118*(u-.5)))
        g.label(p,'mattock_inlay')
        for j in (-1,1):
            # The gilt lip and the dark recess stay beyond the glass.
            g.block([s*.039,1.216+j*.0176,.012],[.0018,.0042,.123],GUN,chamfer=.00047)
            g.block([s*.040,1.216+j*.0179,.012],[.0019,.0015,.122],GOLD,chamfer=.00029)
            g.block([s*.0388,1.216+j*.0343,.010],[.0024,.0014,.130],
                    'brushed:a39b89',chamfer=.00027)
        for j in (-1,1):
            g.block([s*.039,1.216,.012+j*.0609],[.0014,.035,.0028],GUN,chamfer=.00039)
            g.block([s*.040,1.216,.012+j*.0612],[.0019,.036,.0016],GOLD,chamfer=.00028)
        for dz in (-.046,.069):
            for dy in (-.027,.027):
                g.nail([s*.038,1.216+dy,dz],X*s,.0073,GUN)
                g.nail([s*.0408,1.216+dy,dz],X*s,.0057,GOLD)
        g.nail([s*.039,1.216,.082],X*s,.0089,STEEL)
    # Deliberate nicks and file lines along the adze. The centre stays
    # on the weaponTip socket so all grades have equal physical reach.
    rng=np.random.default_rng(230)
    for j in range(14):
        t=rng.uniform(-.92,.92)
        u=np.linspace(rng.uniform(.777,.929),.992,6)
        p=broad(u,t+.061*(u-.995),1.)
        g.tube(p,.00056,GUN if j%3 else GOLD,4,cap=False)

def grades(bundle):
    g=bundle.tier(1)
    # A bronze binding takes the shock carried down into the old handle.
    g.turn([(.85,.021),(.867,.025),(.905,.025),(.929,.025),(.939,.021)],'hide:553124',16)
    for y in (.861,.928,1.059):
        g.band(y,.031 if y>1 else .026,.015,OX,13)
        g.wire(y,.032 if y>1 else .027,.0019,GOLD,14)
    g.braid(.858,.929,.026,4,.0022,'rope:da9957',5)
    g.braid(.858,.929,.026,-4,.0022,'rope:da9957',5)
    g=bundle.tier(2)
    for y in (.170,.217,.638,.661):
        g.wire(y,.020,.0028,GOLD,14)
    g.band(1.15,.039,.018,BLUE,16)
    g.studs(1.15,.039,.005,6,GOLD)
    for s in (-1.,1.):
        g.tube([[s*.029,.876,0],[s*.032,.929,0],[s*.036,1.009,0],[s*.034,1.108,0],
                [s*.046,1.167,0]],[.002,.005,.003,.005,.008],GOLD,7)
    g=bundle.tier(3)
    # Gilded ash leaves reflect the laurel carving on the old gate.
    for j in range(5):
        with g.frame(rot=ry(j*72.+18.)):
            g.pearl([0,1.162,.043],[.006,.011,.006],BLUE)
            g.tube([[0,1.163,.045],[0,1.139,.050],[0,1.107,.042],[0,1.076,.037]],[.004,.006,.004,.0006],GOLD,6)
    for s in (-1,1):
        g.nail(X*s*.041+Y*1.216-Z*.064,X*s,.017,GOLD,11)
        g.nail(X*s*.049+Y*1.216-Z*.064,X*s,.011,BLUE,10)
    g.band(-.124,.0238,.019,BLUE,14)
    g.studs(-.124,.024,.0046,5,GOLD)

def forge():
    bundle=Bundle('mattock','r')
    g=bundle.parts['primary']
    haft(g)
    head(g)
    grades(bundle)
    bundle.anchor('weaponTip',TIP)
    bundle.anchor('weaponBase',BUTT)
    bundle.anchor('beak',PEAK)
    bundle.anchor('support',SPAN*Y)
    bundle.anchor('check',.82*Y)
    bundle.anchor('shield',SPAN*Y)
    return bundle
