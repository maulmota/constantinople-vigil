"""The Spatharios cuirass and flexible skirt consist of overlapping metal lamellae."""
from tailor import *

def peen(g,center,radius,normal,material):
    # Render hundreds of studs at low geometric cost. The rim sits below the
    # plate, the highly polished centre about three millimetres above it.
    tangent=basis(normal,Y if abs(normal[1])<.88 else X)
    theta=np.linspace(0,TAU,7)
    xy=vec(np.sin(theta),0,np.cos(theta))@tangent.T
    p=np.array([center+xy*radius,center+normal*radius*.6+np.zeros_like(xy)])
    n=np.stack([unit(xy*.78+normal*.46),np.broadcast_to(normal,xy.shape)])
    g.grid(p,material,lum=np.array([.63,1.30])[:,None],normal=n)

def lamella(g,pt,warm):
    """pt takes 2D fractional coordinates (y, x) plus a relief offset."""
    u,v=np.meshgrid([-.506,-.429,.00,.422,.498],[0.,.064,.839,1.])
    u[0]*=.91
    u[-1]*=.90
    bevel=np.array([-.0006,.0023,.0039,.0031,.001])[None]+np.array([.004,.006,.001,0.])[:,None]
    p=pt(v,u,bevel)
    lum=np.array([.88,1.14,.92,.66])[:,None]*np.array([.64,1.06,1.,1.1,.76])[None]
    g.grid(p,warm,lum)
    for i,j in ((0,1),(2,3)):
        center=.5*(p[i,j]+p[i+1,j])
        if i==0: center+=.059*(p[-1,j]-p[0,j])
        n=unit(np.cross(p[i,3]-p[i,1],p[-1,j]-p[0,j]))
        peen(g,center+.0010*n,.0038,n,'brass:e9bb79')

def shirt(g):
    rng=np.random.default_rng(2411)
    shades=['bronze:c3975e','bronze:ae8356','bronze:b58957','bronze:bc915b','bronze:aa7c48']
    # Three movable lower courses tuck under the belt. Six rows above it
    # follow the gradual taper to the clavicle.
    shape=np.vstack([np.array([[.819,.23,-.169,.186],[.872,.213,-.156,.176],[.918,.198,-.148,.167]]),g.body[:-1]])
    with g.frame(bone=g.chest):
        g.panel(expand(shape[3:-3],.011),SOOT,segments=54,repeat=4)
    with g.frame(bone=g.skirt):
        g.panel(expand(shape[:6],.015),SOOT,segments=54,repeat=4)
    for row,(start,end) in enumerate([(a,b) for a,b in zip([.832,.895,.95,1.03,1.092,1.154,1.216,1.278,1.34,1.402],
                                                               [.899,.959,1.01,1.098,1.16,1.222,1.284,1.346,1.408,1.446])]):
        count=32
        with g.frame(bone=g.skirt if row<3 else g.chest):
            for j in range(count):
                middle=TAU*(j+.5)/count
                def surface(v,u,height):
                    y=start+(end-start)*v
                    section=cross_section(shape,y,.016 if row>2 else .019)
                    return ellipse(section,middle+u*TAU/count,offset=height)
                lamella(g,surface,rng.choice(shades))
        if row in [0,3,9]:
            with g.frame(bone=g.skirt if row<3 else g.chest):
                y=start+.001 if row<9 else end-.001
                ring=ellipse(cross_section(shape,y,.025),np.linspace(0,TAU,48,endpoint=False))
                g.tube(ring,.0043,'bronze:daaa67',5,closed=True)
    # Reinforced harness rides over the topmost row, the straps continue
    # down both chest and back and disappear just behind the waist clasp.
    for s in [-1,1]:
        levels=np.linspace(1.035,1.442,14)
        # Each strap is laid over the relief of the individual plates.
        # Carry its curved section right across the shoulder before it returns.
        section=cross_section(shape,levels,.030)
        a=.72+.061*np.sin((levels-1.03)*np.pi/.43)
        front=ellipse(section,s*a)
        back=ellipse(section,s*(np.pi-a))[::-1]
        path=np.vstack([front,[s*.139,1.465,.110],[s*.128,1.489,.075],[s*.123,1.492,.015],
                        [s*.128,1.485,-.051],[s*.139,1.464,-.084],back])
        norms=np.array([[s*.72,0,1]]*len(levels)+[[s*.56,.35,.83],[s*.40,.75,.59],[s*.26,1,.00],
                      [s*.40,.81,-.50],[s*.61,.42,-.83]]+[[s*.72,0,-1]]*len(levels))
        ribbon(g,path,.029,'hide:4a3021',normal=norms,depth=.004,pipe='hide:795032')
        for c,n in zip(path[::2],norms[::2]):
            peen(g,c+unit(n)*.003,.0049,unit(n),'brass:deaf73')

def shoulder(g,side):
    u,e=[g.b[j+'_'+side] for j in ('upperarm','lowerarm')]
    normal=unit([1. if side=='l' else -1.,.95,.07])
    with g.frame(u,basis(e-u,normal),bone='upperarm_'+side):
        lines=[(-.096,.025),(-.078,.061),(-.054,.084),(-.035,.096),(-.006,.102),
               (.042,.103),(.08,.097),(.133,.089),(.164,.079)]
        g.turn(lines,'hide:4b3022',22,start=-1.53,end=1.53)
        g.turn([(-.093,.040),(-.078,.064),(-.058,.086),(-.043,.093)],'bronze:b99154',16,
               start=-1.45,end=1.45)
        a=np.linspace(-1.45,1.45,15)
        g.tube(vec(.09*np.sin(a),-.052,.09*np.cos(a)),.003,'brass:c39657',5)
        for j in range(4):
            start=-.053+j*.053
            for k in range(7):
                def surface(v,u,height):
                    y=start+.059*v
                    a=-1.47+(k+.50+u)*(2.94/7)
                    r=np.interp(y,*np.asarray(lines).T)+height+.004
                    return vec(r*np.sin(a),y,r*np.cos(a))
                lamella(g,surface,'bronze:b68b55')
        for sign in (-1,1):
            g.tube([[rad*np.sin(sign*1.51),y,rad*np.cos(1.51)] for y,rad in lines],
                   .006,'hide:735039',5)
        for end in [.16]:
            a=np.linspace(-1.51,1.51,16)
            g.tube(vec(.086*np.sin(a),end,.086*np.cos(a)),.004,'brass:d1a462',6)

def niketas(g):
    cobalt='cloth:223662'
    linen='silk:e2d3b4'
    g.torso(cobalt)
    g.skirts([(.398,.303,-.228,.245),(.418,.305,-.224,.248),(.452,.300,-.218,.245),
            (.51,.295,-.214,.235),(.57,.284,-.199,.229),(.64,.273,-.193,.212),(.71,.258,-.176,.20),
            (.78,.240,-.171,.191),(.83,.226,-.163,.181),(.88,.208,-.152,.169),(.91,.195,-.141,.155),
            (.96,.181,-.132,.154),(1.018,.17,-.126,.146)],cobalt,'trim:cfad74',.036,.015)
    with g.frame(bone=g.skirt):
        p=g.panel([
            (.361,.297,-.217,.237),(.365,.298,-.217,.237),(.391,.296,-.217,.233),
            (.427,.295,-.211,.232),(.462,.274,-.184,.195)],linen,segments=72,repeat=5,pleat=.013)
        g.tube(p[0,:-1],.0022,'silk:ba9857',5,closed=True)
    shirt(g)
    g.belt(.050,material=SOOT,extra=.035,fall=.003)
    # Short upright collar. The gold fret is visible from the chase camera.
    collar=[(1.458,.184,-.100,.130),(1.471,.158,-.09,.124),(1.49,.103,-.059,.112),
            (1.502,.095,-.052,.107),(1.505,.090,-.047,.102),(1.494,.065,-.034,.091)]
    g.panel(collar,cobalt,segments=40,repeat=4)
    ribbon_y=cross_section(collar[:-1],np.linspace(1.482,1.501,4),.0023)
    g.panel(ribbon_y,'trim:ddbc73',segments=40,repeat=7)
    for side in ('l','r'):
        g.sleeves(side,cobalt,cuff='trim:d2b477',long=True,volume=.985)
        shoulder(g,side)
        g.greaves(side,high=True,leather='hide:493327',trim='hide:7c5233')
    g.tints={'Cobbler':[.82,.74,.71],'Hose':[.59,.55,.48]}
