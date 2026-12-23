"""Tripartite book of glass. Hinge axes parallel the spine (+Z)."""
from armswork import *

HOLD=basis(-X,Z)
SPINE=.079
WIDTH=.202
HALF=.137
FINGER=vec3(.0007,-.0126,.0148)
LEAF=vec3(0,.0135,0)
FOLIO=vec3(0,.0238,0)
PAGE=vec3(.198,.003,.134)
HINGE=.014

def book_frame(s,cover,glaze,leaf):
    return rz(cover*s),rz(glaze*s),rz(leaf*s)

def handle(g):
    # The transverse brass handhold stands clear of both folding boards.
    with g.frame(rot=rz(90.)):
        g.turn([(-.074,.0125),(-.059,.0134),(.05,.0134),(.074,.0115)],GUN,12,cap=True)
        g.grip(-.056,.056,.0164,'hide:593529','rope:c69553',7)
        for s in (-1.,1.):
            with g.frame([0,s*.061,0],rx(90.-90.*s)):
                g.turn([(-.004,.013),(-.003,.018),(.001,.020),(.009,.020),
                        (.012,.016),(.014,.0125),(.014,.0085)],GOLD,18)
                g.band(.005,.0203,.0028,RED,18,bevel=.00055)
    for s in (-1,1):
        g.tube(path([[s*.066,0,0],[s*.081,.011,0],[s*.082,.036,0],
                    [s*.049,.059,0],[s*.013,.069,0]],14),.009,OX,7)
        g.tube(path([[s*.081,.029,0],[s*.082,.044,s*.026],[s*.043,.058,s*.063],
                     [s*.010,.069,s*.068]],11),.005,GOLD,6)
        g.nail([s*.089,.024,0],X*s,.012,GOLD,10)
        g.nail([s*.0938,.024,0],X*s,.007,BLUE,9)
    with g.frame([0,SPINE,0],rx(90)):
        g.turn([(-.151,.012),(-.144,.019),(-.123,.019),(.128,.019),(.145,.017),(.151,.012)],BLUE,16,cap=True)
        for h in (-.132,-.083,0,.083,.132):
            g.band(h,.021,.012,GOLD,15)
            g.band(h,.022,.004,'enamel:982a20',15)
        for s in (-1.,1.):
            with g.frame([0,s*.146,0],rx(90.-90.*s)):
                g.turn([(-.004,.0165),(-.002,.018),(.003,.018),(.006,.0145),
                        (.009,.010),(.011,.004)],GOLD,20)
                g.flat_end(.011,.004,GOLD,20)
    # Bookmark tassel with a blue taper and an engraved gold stop.
    g.tube([[0,SPINE,-.140],[0,.075,-.167],[.007,.046,-.175],
            [.013,.019,-.177],[.017,.009,-.182]],[.004,.004,.004,.003,.002],RED,6)
    g.pearl([.017,.008,-.182],[.007,.013,.007],GOLD)
    g.pearl([.016,-.002,-.181],[.006,.012,.006],BLUE)

def cover(g,s):
    c=X*(.103*s)
    g.block(c,[.205,.015,.281],'hide:402334',chamfer=.003)
    # A continuous outer board, enamel in the centre and a rolled metal edge.
    u,v=grid(15,18)
    q=vec(s*.103+(u-.5)*.1956,-.008,.27*(v-.5))
    g.label(q,'cover')
    for t in (-1,1):
        g.block(c+Z*t*.138,[.203,.018,.0058],GOLD)
        for x in (.014,.192):
            at=vec3(s*x,-.008,t*.126)
            g.nail(at,-Y,.0106,GOLD,10)
            g.nail(at-Y*.005,-Y,.0065,RED,9)
    for x in (.003,.2045):
        g.block([s*x,0,0],[.005,.017,.275],OX)
    # Lapis and niello catches and three split strap hinges at the spine.
    for h in (-.091,0,.091):
        g.rod([0,0,h-.02],[0,0,h+.02],.011,GOLD,10)
        g.block([s*.012,0,h],[.022,.02,.015],OX)
    g.block([s*.207,.002,.008],[.013,.022,.043],GOLD)
    g.nail([s*.212,.002,.008],X*s,.0093,BLUE)
    g.block([s*.105,.008,0],[.194,.004,.269],'trim:d8c188')

def glass(g,s):
    # A free leaf between each outside board and its manuscript. Its dark
    # core and pale bevels remain visible as three planes in the charged fan.
    g.block([s*.103,0,0],[.198,.005,.273],'gem:296675',chamfer=.0016)
    for z in (-.135,.135):
        g.block([s*.103,0,z],[.198,.0045,.0031],GOLD,chamfer=.00065)
    g.block([s*.201,0,0],[.0048,.0058,.270],'gem:9dd7c4')
    # Paired compass rays emerge when the cover opens behind the leaves.
    with g.frame(vec3(s*.110,.0028,.016),scale=[1.,.068,1.]):
        g.nail(O,Y,.035,GOLD,12)
        for j in range(8):
            a=j*TAU/8.
            v=vec3(sin(a),0,cos(a))
            g.tube([v*.02,v*.052,v*.084],[.003,.005,0.],OX,8,cap=False)
        g.nail(Y*.017,Y,.021,BLUE,10)

def folio(g,s):
    # Viewed from the reader's shoulder, page L lies at positive X. The
    # top of each illuminated scene and its lettering point towards +Z.
    g.block([s*.101,-.0015,0],[WIDTH,.006,2*HALF],'gem:48656d',chamfer=.001)
    u,v=grid(19,26)
    x=s*.101-(u-.5)*.196
    height=.0027+.0021*np.sin(u*pi)*np.sin(v*pi)
    q=vec(x,height,.270*(v-.5))
    g.label(q,'folio_left' if s>0 else 'folio_right')
    for x0 in (.0016,.200):
        g.block([s*x0,.0003,0],[.0036,.006,.273],GOLD,chamfer=.00061)
    for z in (-.1358,.1358):
        g.block([s*.101,.0002,z],[.201,.006,.0028],GOLD,chamfer=.00056)
    for i in range(5):
        z=(i-2)*.052
        g.rod([0,.0005,z-.009],[0,.0005,z+.009],.0057,OX,9)
    for sign in (-1,1):
        # Two raised settings are outside the illuminated and written work.
        g.nail([s*.198,.003,.134*sign],Y,.0051,OX,7)
        g.nail([s*.198,.005,.134*sign],Y,.0031,AQUA,7)

def grades(b):
    g=b.tier(1)
    for t in (-.115,-.064,.064,.115):
        with g.frame([0,SPINE,t],rx(90.)):
            g.band(0,.022,.009,OX)
            g.wire(0,.022,.0018,GOLD)
    g=b.tier(2)
    for s in (-1,1):
        g.tube(path([[0,SPINE,.115*s],[.034,.067,.128*s],
                     [.014,.064,.152*s],[0,SPINE,.166*s]],11),.0041,GOLD,6)
        g.tube(path([[0,SPINE,.115*s],[-.034,.067,.128*s],
                     [-.014,.064,.152*s],[0,SPINE,.166*s]],11),.0041,GOLD,6)
        g.pearl([0,SPINE,.161*s],[.011,.013,.015],AQUA)
    g=b.tier(3)
    for s in (-1,1):
        c=vec3(s*.086,.032,0)
        g.nail(c,X*s,.022,GOLD,12)
        g.nail(c+X*s*.010,X*s,.012,BLUE,9)
    # Free facets on the leading end of the spine. These tilt with the
    # whole book rather than crossing a character's moving fingertips.
    with g.frame([0,SPINE,.169],rx(90.)):
        g.turn([(0,.009),(.007,.016),(.016,.014),(.038,0)],'gem:58cfb4',6)
        g.wire(.009,.015,.0025,GOLD,10)

def forge():
    b=Bundle('codex','l',HOLD)
    handle(b.parts['primary'])
    b.spec['gripPose']={k:q for k,q in handposes().items() if k.endswith('_l')}
    for k,s in [('L',1),('R',-1)]:
        case,panel,ink=book_frame(s,9.,3.,6.)
        cover(b.component('cover'+k,[s*HINGE,SPINE,0],case,small=False),s)
        glass(b.component('glass'+k,LEAF,panel,parent='cover'+k),s)
        folio(b.component('folio'+k,FOLIO,ink,parent='cover'+k,small=False),s)
        b.anchor('page'+k,PAGE*[s,1,1],'folio'+k)
    grades(b)
    b.anchor('weaponBase',[0,SPINE,-.150])
    b.anchor('weaponTip',[-.117,.004,.049],'folioR')
    b.anchor('shield',[0,SPINE,.143])
    b.spec['sockets']['muzzle']=socket('index_03_r',FINGER)
    return b
