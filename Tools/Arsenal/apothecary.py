"""Cloth and small possessions for Irene and Yusuf, including six belted phials."""
from tailor import *

def purse(g,center,yaw,scale=1.,leather='hide:603823'):
    with g.frame(center,ry(yaw)@rz(-6),scale,bone='pelvis'):
        g.turn([(-.067,0),(-.065,.036),(-.057,.054),(-.045,.06),(.029,.059),(.045,.057),
                (.051,.05),(.048,.041),(.034,.039),(.03,0)],
               leather,20,oval=(1.,.60),flute=lambda h,a:1+.032*np.cos(6*a+5*h))
        for side in (-1,1):
            g.tube([[.043*side,.048,.019],[.047*side,-.03,.018],[.044*side,-.051,.02],
                    [.03*side,-.057,.019],[.012*side,-.064,.009],[0,-.064,.01]],
                   .002,EDGE,5)
        x=np.linspace(-1.,1.,15)[None,:]
        rows=np.array([[-.023,.0400],[-.018,.043],[.013,.044],[.044,.039],[.057,.028],[.062,.003],
                       [.059,-.016],[.045,-.025],[.023,-.030]])
        y,z=rows.T[:,:,None]
        flap=vec(x*.056,y+.017*x*x*ramp(y,.027,-.022),z*(1.-.41*x*x))
        g.grid(flap,'hide:7a4a32',lum=np.array([.77,1.14,1.,1.,1.13,1.,1.,1.,.8])[:,None])
        g.tube(flap[0],.003,'hide:9a6e4a',5)
        tie=[[0,-.060,.022],[0,-.044,.037],[0,-.027,.043],[0,-.021,.048],[0,-.009,.047]]
        ribbon(g,tie,[.007,.011,.011,.014,.014],BELT,pipe='hide:886044')
        g.pearl([0,-.009,.049],[.007,.007,.0045],GOLD,8,4)
        for side in (-1,1):
            strap=[[side*.025,.016,-.026],[side*.025,.052,-.027],[side*.022,.097,-.049],
                   [side*.022,.131,-.063],[side*.023,.143,-.079],[side*.023,.140,-.098],[side*.024,.07,-.092]]
            ribbon(g,strap,.025,BELT,normal=[[0,0,1]]*3+[[0,.5,1],[0,1,0],[0,.5,-1],[0,0,-1]])
            g.pearl([side*.022,.093,-.043],.0036,GOLD,6,4)

def phial(g,material):
    # A narrow glassy coloured body, bright shoulder and separate wax-sealed cork.
    g.turn([(-.072,0),(-.072,.010),(-.07,.014),(-.068,.015),(-.012,.015),
            (.004,.014),(.017,.014),(.022,.013),(.026,.009),(.028,.008),(.034,.008)],material,12)
    g.turn([(.014,.014),(.018,.014),(.024,.012),(.028,.008),(.033,.008),
            (.034,.011),(.039,.011),(.04,.007)],'gem:c3b78e',12)
    g.turn([(.035,.006),(.04,.008),(.043,.01),(.052,.011),(.053,.009),(.054,0)],'wood:bd8c54',10)
    g.band(.034,.0115,.004,'brass:d4a562',10)
    g.band(-.066,.0153,.004,'bronze:ddb078',10)
    g.band(-.014,.018,.036,'hide:653923',12)
    for y in (-.030,.002):g.band(y,.0182,.0021,EDGE,10,bevel=.0006)
    g.pearl([0,-.013,.018],[.0029,.003,.0015],'bronze:bd804e',5,3)

def strap_ring(g,p,r,scale=1.):
    with g.frame(p,r@rx(90),scale):
        g.wire(0.,.019,.0031,GOLD,14,5,oval=(1.21,.88))

def satchel_rack(g):
    with g.frame(bone='pelvis'):
        radius=.235
        def point(a):
            return np.array([radius*np.sin(a),.965,.018+.204*np.cos(a)])
        for a in [.402,1.21]:
            origin=point(a)
            with g.frame(origin,ry(np.rad2deg(a))):
                ribbon(g,[[0.,.0,-.016],[0.,.024,-.022],[0.,.074,-.024],[0.,.083,-.032],
                          [0.,.082,-.057],[0.,.036,-.075]],.028,'hide:69412f',
                       normal=[Z,Z,Z,Y,-Z,-Z])
                g.pearl([0.,.038,-.019],.004,GOLD,7,3)
        row=np.linspace(.242,1.408,22)
        rail=np.array([point(a) for a in row])
        for y in [-.013,.009]:
            g.tube(rail-.018*unit((rail-Y*.965))+Y*y,.006,BELT,6)
        colors=['8a3026','d3ad5f','e69225','367c65','82a2a3','ac4a26']
        for i,a in enumerate(np.linspace(.317,1.32,6)):
            with g.frame(point(a),ry(np.rad2deg(a))@rz(4*np.cos(i*2.2))):
                phial(g,'gem:'+colors[i])

def bib(g):
    leather='hide:3b2a21'
    # The front follows its own narrow cut across the chest. The lower
    # section fans outward, then yields to the knees below the waist.
    rng=np.random.default_rng(11)
    def burn(p):
        x,y,z=np.moveaxis(p,-1,0)
        distress=np.sin(12*x+7*y)*.12+np.sin(26*x-19*y)*.092+np.sin(56*y+19*x)*.083
        grime=.40*np.exp(-((x+.06)/.073)**2-((y-1.267)/.061)**2)
        return np.clip(.96+distress-grime+rng.normal(0.,.069,y.shape),.39,1.3)
    f=np.linspace(-1.,1.,29)[None,:]
    lines=cross_section(g.body[:-1],np.linspace(.999,1.40,25),.0185)
    y=lines[:,0,None]
    angle=f*(1.41-.75*ramp(y,1.072,1.40))
    p=ellipse(lines[:,None,:],angle,pleat=.003)
    p[...,1]+=.0050*f*f*ramp(y,1.20,1.40)
    p[...,2]+=.0024*np.cos(40*f+.7*y)+.008*ramp(y,1.0,1.3)
    g.grid(p,leather,burn(p))
    for j in (0,-1):
        g.tube(p[:,j],.0032,EDGE,5)
    g.tube(p[-1],.0028,'hide:9c6342',5)
    for side in (-1.,1.):
        # One shoulder strap crosses behind the other. In front, it threads
        # through a pair of brass rings and onto riveted apron tabs.
        c=side
        front=[[c*.097,1.387,.167],[c*.099,1.403,.164],[c*.107,1.428,.146],
               [c*.116,1.45,.120],[c*.116,1.48,.081],[c*.11,1.490,.046],
               [c*.112,1.492,.001],[c*.118,1.484,-.045],[c*.116,1.459,-.085],[c*.108,1.436,-.106]]
        normal=[Z,Z,Z,[0,.4,1],[0,.7,.7],Y,Y,[0,1,-.5],[0,.5,-1],-Z]
        ribbon(g,front,.03,'hide:70432e',normal=normal,pipe=EDGE)
        strap_ring(g,front[2],ry(c*15)@rx(-21))
        strap_ring(g,front[-1],ry(-c*23)@rx(16))
        g.pearl(front[0]+Z*.003,.0058,GOLD,6,4)
        g.pearl(front[-2]-Z*.005,.0045,GOLD,6,4)
        back=np.array([[-c*.114,1.015,-.108],[-c*.092,1.063,-.126],[-c*.069,1.116,-.145],
                       [-c*.029,1.184,-.155],[c*.006,1.25,-.162],[c*.041,1.31,-.160],
                       [c*.078,1.368,-.138],[c*.099,1.411,-.121],[c*.108,1.436,-.106]])
        if side>0:
            back[1:-1,2]-=.009
        ribbon(g,back,.026,'hide:74472d',normal=-Z,depth=.003,pipe='hide:935c38')
        for pos in [back[1],back[-2]]:
            g.pearl(pos-Z*.004,.004,COPPER,6,4)
    disc(g,[.0,1.238,-.178],.021,ry(180),metal=COPPER,stone='gem:3c6e61',pins=4,detail=False)
    with g.frame(bone=g.skirt):
        y=np.linspace(.521,1.024,30)
        base=cross_section(g.skirtlines,y,.0155)
        def panel(u,height,relief=.0):
            cut=1.089+.267*ramp(height,.521,1.015)
            lines=cross_section(g.skirtlines,height,.017+relief)
            p=ellipse(lines,u*cut,pleat=.011)
            p[...,1]+=.019*u*u*ramp(height,1.,.52)
            return p
        u,v=np.meshgrid(np.linspace(-1.,1.,42),y)
        p=panel(u,v)
        g.grid(p,leather,burn(p))
        for line in [p[:,0],p[:,-1],p[0]]:
            g.tube(line,.0035,'hide:795138',5)
        # Welted outside pockets follow the same skirt function, so cuffs and
        # trim turn with the base instead of hovering in front of the apron.
        for a,b,bot,top in [(.112,.784,.713,.868),(-.751,-.505,.787,.884)]:
            u,v=np.meshgrid(np.linspace(a,b,9),np.linspace(bot,top,7))
            h=.004+.012*np.sin((u-a)*np.pi/(b-a))*(v-bot)/(top-bot)
            p=panel(u,v,h)
            g.grid(p,'hide:63412d',burn(p))
            for line in (p[:,0],p[:,-1],p[-1],p[0]):
                g.tube(line,.0022,'hide:946648',5)
            g.tube(p[-1]-.007*Y,.0013,'trim:a46e43',4)

def yusuf(g):
    robe='cloth:254944'
    g.torso(robe,pleat=.009)
    g.skirts([(.354,.304,-.226,.235),(.373,.307,-.229,.238),(.40,.308,-.226,.242),
              (.46,.303,-.225,.236),(.52,.302,-.215,.235),(.594,.295,-.207,.229),
              (.663,.273,-.200,.216),(.72,.259,-.187,.203),(.774,.244,-.178,.197),
              (.837,.224,-.167,.184),(.9,.212,-.151,.173),(.934,.2,-.141,.165),
              (.981,.186,-.135,.154),(1.03,.168,-.121,.141)],robe,'cloth:416056',.023,.014)
    g.panel([(1.468,.116,-.067,.114),(1.481,.111,-.060,.109),(1.492,.094,-.042,.105),
             (1.498,.09,-.043,.101),(1.495,.063,-.032,.084)],'cloth:29453e',segments=44,repeat=3)
    for side in ('l','r'):
        g.sleeves(side,robe,cuff='cloth:39554f',volume=1.03)
        g.greaves(side,high=True,leather='hide:41352d',trim='hide:594437')
    bib(g)
    g.belt(.048,material='hide:4b3123',extra=.031,fall=.004)
    purse(g,[-.205,.912,.132],-59,.97)
    satchel_rack(g)
    g.tints={'Cobbler':[.55,.67,.66],'Hose':[.45,.53,.55]}

def tiny_bell(g,center,scale=1.):
    with g.frame(center,rx(-20),scale):
        g.turn([(-.010,.014),(-.007,.012),(-.003,.01),(.006,.009),(.010,.006),(.012,.001)],
               'brass:d8a15a',14,oval=(1.,.38))
        g.wire(-.008,.014,.0018,'brass:f2c875',12,5,oval=(1.,.38))
        g.pearl([0,-.012,0],.0037,'brass:ffd391',7,5)
        with g.frame([0,.014,0],rx(90)):
            g.wire(0,.003,.001,GOLD,8,4)

def clavi(g,section,ivory,wine,*,skirt=False):
    """Cut two longitudinal clavi into the tunic front and two into its back.

    Both colors share a continuous surface, normal field and exact joint
    weights on the seam. This matters around the belt and over a moving knee.
    """
    rows=np.asarray(section)[:,None,:]
    y=rows[...,0]
    a=np.linspace(-np.pi,np.pi,113)[None,:]
    wave=cloth_wave(a,y)
    depth=(.011+.014*ramp(y,.92,.36)) if skirt else .009*ramp(y,1.48,1.35)
    p=ellipse(rows,a,pleat=depth)
    if skirt:
        p[...,1]+=(.010*np.sin(4*a+.54)+.005*np.sin(9*a))*ramp(y,.91,.263)
        # A darker worn fold below the doubled hem and a shadow at the belt.
        shade=(.91+.122*wave)*(.88+.12*ramp(y,.288,.405))*(1.-.20*ramp(y,.72,1.032))
    else:
        shade=(.98+.073*wave)*(1.-.24*ramp(y,1.113,1.036))
    n,_=normals(p.reshape(-1,3),grid_faces(*p.shape[:2]))
    n=n.reshape(p.shape)
    n[:,0]=n[:,-1]=unit(n[:,0]+n[:,-1])
    # Keep white silk off the dye-mask tile. The wine ground in each stripe
    # responds to inventory dyes while its thin gilt selvedges retain color.
    centers=(10,46,66,102)
    mats=[ivory]*112
    for c in centers:mats[c-2:c+2]=[wine]*4
    splits=[0]+[i for i in range(1,112) if mats[i]!=mats[i-1] or i in (28,56,84)]+[112]
    for start,end in zip(splits,splits[1:]):
        sl=np.s_[:,start:end+1]
        g.grid(p[sl],mats[start],shade[sl],normal=n[sl])
    for c in centers:
        for i in (c-2,c+2):
            g.tube(p[:,i]+.001*n[:,i],.00215,'trim:c89754',5)
    return p

def irene(g):
    # Ivory must remain unambiguous beside the Empress under amber lighting.
    # The clasp and votive bell are only worn on the front.
    robe='silk:ecdfc7'
    wine='cloth:792d3d'
    gold='trim:d2a359'
    lines=[*g.body[:-3],(1.448,.135,-.061,.102),(1.453,.114,-.054,.100)]
    torso=clavi(g,lines,robe,wine)
    neck=np.array([lines[-1],(1.458,.101,-.047,.098),(1.462,.088,-.041,.096),
                   (1.465,.077,-.037,.093),(1.467,.063,-.031,.091),(1.449,.039,-.010,.068)])
    a=np.linspace(-np.pi,np.pi,113)[None,:]
    rim=ellipse(neck[:,None,:],a,pleat=.002)
    rim[0]=torso[-1]
    banded_panels(g,rim[:4],gold,repeat=8)
    banded_panels(g,rim[3:],robe,repeat=4)
    g.tube(rim[0,:-1],.0024,'silk:976337',5,closed=True)
    # A hanging embroidered tab follows the curve of the sternum.
    tab=cross_section(lines,np.linspace(1.354,1.454,9),.005)
    path=ellipse(tab,0.,pleat=.008)
    ribbon(g,path,.052,wine,normal=Z,depth=.0024,pipe=THREAD)
    tiny_bell(g,ellipse(cross_section(lines,1.392,.012),0.,pleat=.008),1.35)
    skirt=[(.263,.334,-.251,.284),(.28,.338,-.249,.277),(.312,.333,-.241,.269),
            (.36,.320,-.228,.252),(.435,.308,-.220,.249),(.50,.295,-.216,.248),
            (.55,.292,-.213,.243),(.64,.270,-.196,.223),(.718,.249,-.179,.209),
            (.796,.227,-.159,.187),(.87,.199,-.143,.165),(.914,.18,-.135,.157),
            (.956,.168,-.129,.146),(.99,.156,-.118,.141),(1.04,.141,-.103,.130)]
    with g.frame(bone=g.skirt):
        body=clavi(g,[cross_section(skirt,.312),*skirt[3:]],robe,wine,skirt=True)
        edge=cross_section(skirt,np.array([.263,.266,.284,.292,.303,.312]))
        p=ellipse(edge[:,None,:],a,pleat=.025)
        p[...,1]+=(.010*np.sin(4*a+.54)+.005*np.sin(9*a))*ramp(p[...,1],.91,.263)
        p[-1]=body[0]
        banded_panels(g,p[:3],gold,repeat=16)
        banded_panels(g,p[2:5],wine,repeat=8)
        banded_panels(g,p[4:],'trim:e4b566',repeat=15)
        g.tube(p[0,:-1],.0031,'hide:8d6044',5,closed=True)
        g.tube(p[-1,:-1],.0021,gold,4,closed=True)
    for side in ['l','r']:
        g.sleeves(side,robe,cuff=gold,long=True,volume=.94,lining=wine)
    g.belt(.041,material='hide:643f2b',extra=.025,fall=.002)
    purse(g,[.153,.929,.164],42,.94)
    g.tints={'Hide':[.59,.68,.81],'Cobbler':[.49,.44,.41],'Hose':[.55,.45,.44]}
