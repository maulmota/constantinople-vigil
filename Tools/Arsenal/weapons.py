"""Playable equipment. Each primary is drawn with its first grip at (0,0,0).

Its local +Y is the haft/blade axis and +Z the cutting surface / top detail.
Asset scale is adjusted for the hero's authored height, not at individual joints.
"""
import argparse
from forge import *

def axe(g):
    # A broad forge-welded blade on a long, oval ash stave. The lower corner
    # dips below the eye, making a beard and leaving the poll narrower.
    oval=(.95,1.06)
    g.turn([(-.151,.016),(-.144,.018),(-.131,.018),(-.120,.0145),
            (.06,.0143),(.28,.0162),(.36,.0146),(.55,.0146),(.65,.0172),
            (.91,.019),(1.06,.021),(1.19,.022),(1.254,.021),(1.256,.018)],"wood",16,oval=oval,cap=True)
    g.turn([(-.156,0),(-.156,.015),(-.15,.0205),(-.114,.0205),(-.109,.018)],"iron",14,oval=oval)
    g.band(-.133,.021,.009,"bronze",oval=oval)
    g.grip(-.111,.095,.0165,"hide:6f3925","rope:a76a3f",turns=12)
    g.grip(.268,.548,.0162,"hide:75442b","rope:99633b",turns=15)
    g.turn([(.955,.0195),(1.005,.022),(1.13,.024)],"hide:50271d",16,oval=oval)
    g.braid(.973,1.116,.023,10.5,.0024,"rope:965534",6,oval)
    for y in (.952,.975,1.107):
        g.band(y,.0235,.015,"iron",16,oval)
        g.band(y+.004,.024,.004,"brass",16,oval)
    g.turn([(1.111,.021),(1.117,.030),(1.13,.031),(1.20,.030),
            (1.227,.032),(1.234,.029),(1.235,.022)],"iron:6e7070",20,oval=(1,1.13))
    g.band(1.127,.031,.006,"bronze",18,oval=(1,1.125))
    g.band(1.222,.032,.006,"bronze",18,oval=(1,1.125))
    # Face, polished bevel, eye reinforcement and split inlaid borders.
    def cut(u,v,side):
        d = .010+.235*u
        d -= (u**3)*(.015*(v*2-1)**2+.016*(1-v)**5)
        low = 1.128-.016*u-.124*u**3-.006*np.sin(np.pi*u)
        high = 1.223-.022*np.sin(np.pi*u)+.080*u**2
        h = low+(high-low)*v
        half = .0065+.017*(1-u)**3+.0011*np.sin(np.pi*v)
        half*=1.-.94*np.clip((u-.914)/.086,0.,1.)
        return vec(half*side,h,d)
    for side in (-1.,1.):
        for lo,hi,steps,matl in [(0,.914,18,"iron:86888a"),(.914,1,3,"edge")]:
            u,v = np.meshgrid(np.linspace(lo,hi,steps),np.linspace(0.,1.,20))
            p=cut(u,v,side)
            shading=.79+.17*np.sin(np.pi*v)+.17*np.sin(.36+u*8)
            g.grid(p,matl,shading,reverse=side>0)
        for v in (.065,.93):
            u=np.linspace(.072,.821,14)
            g.tube(cut(u,v,side),.00165,"bronze:e4b06c",5)
        for u in (.773,.82):
            v=np.linspace(.066,.93,12)
            g.tube(cut(u,v,side),.00145,"bronze:e4b06c",5)
        # A low-relief braid, alternating burnished and blackened metal.
        u=np.linspace(.136,.763,34)
        for s in (-1,1):
            v=.492+s*.236*np.sin(4.2*np.pi*(u-.136)/.627)
            g.tube(cut(u,v,side),.0022,"bronze:b18d5b" if s>0 else "brushed:494744",5)
        g.pearl([.03*side,1.166,0],[.005,.010,.010],"brass",10,6)
    for v in (0,1):
        u=np.linspace(0,1,18)
        g.grid(np.stack([cut(u,v,-1),cut(u,v,1)]),"iron",reverse=v==0)
    v=np.linspace(0,1,20)
    g.grid(np.stack([cut(1,v,1),cut(1,v,-1)]),"edge")
    return [0,1.162,.245],[0,-.156,0]

def sabre(g):
    # Shallow sweep, a raised spine, a blue-black fuller and a broad
    # tempered edge. The quillons curve back toward the sword hand.
    g.turn([(-.101,.009),(-.083,.014),(.070,.013),(.094,.011)],"iron",12,cap=True)
    g.grip(-.067,.067,.0158,"hide:412924","rope:996e45",12)
    g.pearl([0,-.086,-.004],[.022,.026,.03],"brass",14,8)
    for s in (-1,1):
        g.pearl([s*.021,-.086,-.004],[.0055,.01,.011],"enamel:284e93",10,6)
    for s in (-1,1):
        u=np.linspace(0,1,14)
        p=vec(0,.086-.027*u**1.65,s*(.013+.108*u))
        rr=.0065+.007*(1-u)**2+.005*u**6
        g.tube(p,rr,"brass",10)
        g.pearl(p[-1],[.011,.013,.014],"bronze",10,6)
    g.pearl([0,.087,0],[.021,.028,.032],"brass",12,9)
    for s in (-1,1):
        g.pearl([s*.019,.087,0],[.0065,.014,.016],"enamel:1d406d",9,5)
        g.tube([[s*.016,.088,-.012],[s*.013,.14,0],[s*.016,.088,.012]],.0036,"brass",6)
    def section(v,t,s):
        # v travels toward point, t from the back edge to the cutting edge.
        y=.099+.829*v
        center=-.137*v**2.65+.014*v
        width=.0255-.006*v+.004*np.exp(-((v-.78)/.13)**2)
        width*=1.-.995*np.clip((v-.852)/.148,0,1)**1.35
        z=center+(t*2-1)*width
        ridge=np.interp(t,[0,.08,.2,.32,.45,.67,.74,1.],[.73,1.02,.62,.61,.96,.88,.69,.045])
        x=s*(.0058-.0026*v)*ridge*(1.-.96*v**18)
        return vec(x,y,z)
    t0=np.array([0,.08,.2,.32,.45,.67,.74,1.])
    vz=np.r_[np.linspace(0,.90,27),np.linspace(.92,1.,7)]
    for s in (-1,1):
        for i,metal in enumerate(["edge","brushed","iron:65697a","brushed","brushed:d1d0cb","brushed","edge"]):
            t,v = np.meshgrid(t0[i:i+2],vz)
            g.grid(section(v,t,s),metal,reverse=s>0)
        v=np.linspace(.09,.43,20)
        g.tube(section(v,.255,s),.0014,"brass",5)
    for t in (0.,1.):
        g.grid(np.stack([section(vz,t,-1),section(vz,t,1)]),"edge",reverse=t==0.)
    return [0,.928,-.123],[0,-.112,-.004]

def buckler(g):
    # Distinct wooden core, leather rim stitched through with studs, bronze
    # umbo and a real transverse fist grip spanning the cavity in the back.
    g.grip(-.077,.077,.0155,"hide:40231a","rope:9a734b",10)
    for sign in (-1.,1.):
        g.tube([[0,.064*sign,0],[0,.082*sign,.005],[0,.096*sign,.024],[0,.103*sign,.065]],
               [.016,.016,.013,.017],"bronze",9)
    with g.frame(rot=rx(90)):
        g.turn([(.063,.080,.42),(.044,.159,.64),(.042,.193,.6),(.048,.201),
                (.058,.196),(.064,.155),(.087,.079),(.084,.074,.53),(.063,.080,.42)],"wood:794226",36)
        g.turn([(.063,.080),(.055,.157),(.056,.191),(.072,.161),(.081,.125),(.088,.089),(.089,.080)],"enamel:29487d",36)
        g.turn([(.039,.187),(.039,.199),(.043,.204),(.049,.206),(.059,.203),(.064,.194),
                (.062,.184),(.046,.182),(.039,.187)],"hide:4d3229",36)
        g.wire(.062,.195,.0035,"brass",36)
        g.wire(.067,.173,.0025,"brass",36)
        for j in range(20):
            with g.frame(rot=ry(18*j)):
                g.pearl([0,.065,.186],[.005,.004,.005],"brass",8,4)
                if j%2==0:
                    g.tube([[-.015,.09,.099],[0,.079,.144],[.015,.09,.099]],.0035,"brass",6)
                    g.pearl([0,.077,.149],[.006,.003,.006],"brass",7,4)
        g.turn([(.071,.099,.53),(.087,.108),(.095,.106),(.096,.087),(.107,.075),(.129,.059),(.143,.036),
                (.15,.014),(.15,0),(.133,0,.51),(.12,.035,.47),(.091,.068,.54),(.071,.099,.53)],"bronze",28)
        g.wire(.096,.099,.0031,"brass",28)
        g.wire(.105,.075,.003,"brass",28)
        g.pearl([0,.149,0],[.025,.012,.025],"brass",12,6)
    return [0,0,.155]

def bell(g,center=O,scale=1,fluted=True):
    # The cavity is modeled too. Dark cast bronze inside, light strike band
    # outside, a separate clapper and pivot visible from below.
    with g.frame(center,scale=scale):
        g.turn([(-.008,.093),(-.001,.101),(.009,.101),(.019,.091),(.024,.084),
                (.049,.072),(.083,.061),(.13,.056),(.157,.049),(.173,.032),(.177,.019),(.179,0)],
               "bronze:bc874e",32)
        g.turn([(-.008,.093),(-.008,.084),(.003,.081),(.027,.068),(.084,.05),(.135,.042),(.159,.029),
                (.165,0)],"bronze:5b3928",24,reverse=True)
        g.wire(.005,.101,.0038,"brass",28)
        g.band(.034,.081,.007,"brass",28)
        g.band(.138,.056,.008,"brass",24)
        g.turn([(.064,.066),(.070,.067),(.082,.064),(.088,.061)],"enamel:64385b",32)
        for h,rad in [(.066,.066),(.082,.064)]:
            g.wire(h,rad,.0022,"brass",24)
        if fluted:
            for i in range(8):
                with g.frame(rot=ry(45*i)):
                    # Cast ribs inside their own setting curl down to the lip.
                    t=np.linspace(0.,np.pi,11)
                    g.tube(vec(.017*np.cos(t),.089+.04*np.sin(t),.056-.003*np.sin(t)),.0043,"brass",6)
                    g.tube([[0,.028,.083],[0,.048,.07],[0,.070,.065],[0,.11,.057],[0,.141,.054]],
                           [.011,.009,.004,.005,.007],"bronze:e0ac65",7)
                    g.pearl([0,.075,.064],[.006,.007,.005],"gem:975777",7,5)
        g.turn([(-.009,.01),(.154,.006),(.169,.017)],"iron:62402a",9)
        g.pearl([0,-.01,0],[.022,.03,.022],"iron:765231",12,6)

def mace(g):
    g.turn([(-.138,.011),(-.129,.021),(-.105,.022),(-.085,.014),(.096,.014),
            (.138,.021),(.218,.018),(.458,.021),(.514,.029),(.537,.03)],"wood:79412b",16,cap=True)
    g.grip(-.079,.105,.0143,"hide:622a31","rope:b68b5a",13)
    g.braid(.15,.47,.021,4,.0025,"brass",5)
    g.pearl([0,-.12,0],[.025,.026,.025],"bronze",12,7)
    for h,rad in [(-.105,.024),(.12,.021),(.14,.022),(.46,.023),(.502,.032)]:
        g.band(h,rad,.013,"brass",16)
    # Flared resonator faces the enemy, set into a reinforced fluted collar.
    g.turn([(.484,.022),(.507,.036),(.541,.063),(.56,.067),(.585,.06),(.606,.045),(.625,.028)],"bronze",24)
    g.wire(.554,.066,.006,"brass",24)
    g.studs(.548,.066,.007,8,"gem:9e5272")
    with g.frame([0,.744,0],rx(180),1.10):
        bell(g)
    return [0,.752,0],[0,-.146,0]

def votive(g):
    g.turn([(-.081,.026),(-.053,.014),(.048,.013),(.069,.021),(.078,.018),(.081,0)],"bronze",12)
    g.grip(-.065,.063,.0142,"hide:5f302d","rope:a36b4c",9)
    bell(g,[0,-.199,0],.72,False)
    g.pearl([0,.076,0],[.016,.021,.016],"gem:754467",10,7)
    return [0,-.223,0]

def siphon(g):
    # A fantastical bronze sea-beast spout with dark glass eyes and an
    # ochre glass reservoir. The pair of graspable hide bindings are exposed.
    g.turn([(-.277,.025),(-.25,.032),(-.224,.03),(-.15,.018),(-.11,.0145),
            (.08,.0145),(.11,.021),(.31,.021),(.355,.015),(.56,.0145),
            (.6,.023),(.76,.03),(.96,.044),(1.05,.03)],"wood:734633",18,cap=True)
    g.grip(-.119,.10,.016,"hide:582e24","rope:987149",11)
    g.grip(.354,.558,.0165,"hide:583125","rope:ae7950",13)
    g.turn([(-.28,0),(-.28,.025),(-.27,.034),(-.254,.038),(-.226,.035),(-.217,.03),(-.182,.027)],
           "bronze",16)
    g.wire(-.252,.038,.003,"brass",16)
    g.band(-.17,.023,.019,"brass",16)
    g.turn([(.11,.019),(.13,.034),(.155,.041),(.276,.041),(.305,.033),(.339,.018)],"bronze",24)
    g.turn([(.16,.042),(.172,.045),(.26,.045),(.272,.042)],"enamel:0f695e",20)
    for y in [.145,.167,.267,.292]:
        g.wire(y,.043,.004,"brass",22)
    for j in range(6):
        with g.frame(rot=ry(60*j)):
            g.tube([[0,.168,.045],[.006,.218,.045],[0,.268,.045]],.0038,"brass",6)
    g.turn([(.58,.019),(.593,.032),(.625,.048),(.66,.046),(.796,.049),(.95,.062),
            (1.047,.047),(1.14,.039),(1.202,.047),(1.216,.044),(1.217,.031),
            (1.192,.028),(1.122,.029)],"bronze:8f5c35",28)
    g.turn([(1.114,0),(1.117,.03),(1.197,.029)],"iron:291613",18,reverse=True)
    g.turn([(1.117,0),(1.117,.027)],"enamel:eb6928",14,reverse=True)
    for h,rad in [(.612,.045),(.642,.051),(.788,.052),(.938,.064),(1.031,.052),(1.153,.045),(1.206,.049)]:
        g.band(h,rad,.012,"brass",22)
    g.turn([(.651,.045),(.67,.060),(.707,.073),(.746,.07),(.77,.059),(.786,.048)],"gem:d2762d",24)
    for i in range(8):
        with g.frame(rot=ry(45*i)):
            g.tube([[0,.64,.049],[0,.675,.063],[0,.717,.075],[0,.758,.066],[0,.79,.05]],
                   [.007,.005,.004,.005,.007],"brass",6)
            g.tube([[0,.79,.049],[0,.84,.056],[0,.938,.064]],.0041,"brass",6)
    for s in (-1,1):
        g.pearl([s*.054,.98,.023],[.023,.03,.024],"brass",12,7)
        g.pearl([s*.068,.988,.027],[.013,.018,.015],"gem:1c625e",12,7)
        g.tube([[s*.051,.972,.033],[s*.06,.928,.064],[s*.048,.866,.069],[s*.026,.82,.056]],
               [.016,.014,.011,.002],"brass",9)
        # Long swept whiskers give the nozzle a different silhouette from a staff.
        g.tube([[s*.035,1.157,.015],[s*.053,1.139,.005],[s*.072,1.091,-.006],[s*.068,1.017,-.017],
                [s*.081,.97,-.03],[s*.105,.952,-.036]], [.011,.009,.008,.006,.004,.002],"brass",8)
    g.tube([[0,.855,.055],[0,.947,.078],[0,1.025,.071],[0,1.071,.057],[0,1.185,.042]],
           [.006,.016,.012,.007,.004],"brass",8)
    return [0,1.217,0],[0,-.28,0]

def flask(g):
    # Glazed peregrine flask with a hand-sized grip, rolled lip and a
    # recessed hollow mouth. One shape shared across all seven inventories.
    # A single flat ceramic foot avoids a collapsed row of pole normals
    # flashing as a black wedge when the drinker lifts the flask.
    g.flat_end(-.172,.028,"enamel:2a8786",20,oval=(.81,1),bottom=True)
    g.turn([(-.172,.028),(-.171,.032),(-.162,.039),(-.148,.052),(-.124,.062),
            (-.1,.061),(-.081,.049),(-.068,.028),(-.059,.013),(.045,.013),(.054,.020),
            (.062,.021),(.066,.016),(.066,.011),(.058,.010),(.036,.010),(.03,0)],
           "enamel:2a8786",20,oval=(.81,1))
    g.band(.056,.021,.011,"brass",18,oval=(.81,1))
    g.grip(-.057,.044,.016,"hide:663621","rope:d0a565",7)
    for y,rad in [(-.163,.041),(-.143,.057),(-.089,.057),(-.072,.038)]:
        g.band(y,rad,.007,"bronze:e3ad5b",18,oval=(.81,1))
    for s in (-1,1):
        with g.frame([s*.047,-.116,0],rz(-90*s)):
            g.wire(.000,.024,.003,"brass",18)
            g.pearl([0,0,0],[.014,.004,.014],"brass",9,5)
    return [0,.066,0],[0,-.172,0]

PRIMARY = dict(varangian=axe,spatharios=sabre,melodos=mace,alchemist=siphon)
SECONDARY = dict(spatharios=buckler,melodos=votive)
SUPPORT = dict(varangian=.432,alchemist=.456)
GRASP = read(HERE/"grasp.json")

def grip(kind,side):
    # Refit on original mesh, preserving the hand scale across the three rigs.
    scale = {"martim":1., "toxotes":.898,"kandelaptes":.96}[SOURCES[kind]]
    return np.array(GRASP["center"])*np.array([1. if side=="r" else -1.,1.,1.])*scale

def palm(kind,side):
    axis=unit(np.array(GRASP["axis"])*np.array([1. if side=="r" else -1.,1.,1.]))
    return basis(axis,grip(kind,side))

def handposes():
    return GRASP["gripPose"]

BASE_ARMS={'martim':'spear','toxotes':'bow','kandelaptes':'staff'}

def to_axis(axis):
    dest=unit(axis)
    t=np.cross(Y,dest)
    return r(unit(t),np.rad2deg(np.arccos(np.clip(dest@Y,-1.,1.)))) if norm(t)>1e-9 else I

def original_props(kind):
    if kind in NEW: return {}
    sockets=manifest(kind)['sockets']
    if kind=='toxotes':
        attach='handL'
        matrix=basis([-.34,.51,.79],sockets[attach]['offset'])
    else:
        attach='handR'
        matrix=to_axis(np.asarray(sockets['weaponTip']['offset'])-sockets['weaponBase']['offset'])
    p=sockets[attach]
    result=dict(primary=attachment(p['bone'],p['offset'],matrix,file=str(model_path(kind,BASE_ARMS[kind]))))
    if kind=='martim':
        p=sockets['shield']
        result['secondary']=attachment(p['bone'],p['offset'],ry(np.rad2deg(1.15)),file=str(model_path(kind,'shield')))
    return result

def make(kind):
    data={}
    stats={}
    if kind in PRIMARY:
        sc=1./SCALE[kind]
        g=Forge()
        tip,butt=PRIMARY[kind](g)
        stats["primary"]=g.save(OUT/kind/"primary.glb")
        offset=grip(kind,"r")
        M=palm(kind,"r")
        data["primary"]=attachment("hand_r",offset,M,sc)
        data["gripPose"]=handposes()
        sockets={"weaponTip":socket("hand_r",offset+M@(np.array(tip)*sc)),
                 "weaponBase":socket("hand_r",offset+M@(np.array(butt)*sc)),
                 "handR":socket("hand_r",offset),
                 "handL":socket("hand_l",grip(kind,"l")),
                 "shield":socket("hand_l",grip(kind,"l"))}
        if kind=="alchemist":
            sockets["muzzle"]=sockets["weaponTip"].copy()
        if kind in SUPPORT:
            sockets["support"]=socket("hand_r",offset+M[:,1]*(SUPPORT[kind]*sc))
        if kind in SECONDARY:
            g=Forge()
            furthest=SECONDARY[kind](g)
            stats["secondary"]=g.save(OUT/kind/"secondary.glb")
            data["secondary"]=attachment("hand_l",grip(kind,"l"),palm(kind,"l"),sc)
            sockets["shield"]=socket("hand_l",grip(kind,"l")+palm(kind,"l")@(np.array(furthest)*sc))
        data["sockets"]=sockets
    g=Forge(small=True)
    flask(g)
    stats["flask"]=g.save(OUT/kind/"flask.glb")
    data["flask"]=attachment("hand_r",grip(kind,"r"),palm(kind,"r"),
                             {"martim":1.,"toxotes":.915,"kandelaptes":.96}[SOURCES[kind]])
    data["flaskGripPose"]={k:v for k,v in handposes().items() if k.endswith("_r")}
    update_outfit(kind,data)
    print(kind, {k:f"{t} tris {s//1024} KiB" for k,(t,s) in stats.items()})

if __name__=="__main__":
    ap=argparse.ArgumentParser()
    ap.add_argument("kinds",nargs="*")
    args=ap.parse_args()
    for k in args.kinds or list(SOURCES):
        make(k)
