"""Fast-spanning arbalest. The lever moves the claw, the cord closes the prods.

Coordinates are local to the trigger grip. +Z fires, +Y is up, +X is the
pilot's left. Every moving attachment is a separate, rigid prop joint.
"""
from armswork import *

TRIGGER=rx(12.)@ry(17.)
PIVOT=vec3(0,.034,.099)
GRIP=vec3(.025,-.037,.151) # relative to the fulcrum
FRONT=rx(-7.)@ry(-28.)
LEVER_ANGLE=59.
BOLT_Y=.115
NOCK_IN=.054
NOCK_OUT=.353
LIMB=.346
BRACE=vec3(.027,BOLT_Y,.486)
CORD=BRACE[0]+sqrt(LIMB**2-(BRACE[2]-NOCK_OUT)**2)
BUTT=vec3(0,.037,-.251)
MUZZLE=vec3(0,BOLT_Y,.566)
RELOAD=vec3(0,BOLT_Y,NOCK_IN)

def mechanism(z,s):
    """Intersection of each rigid prod arc and the half-string circle.

    The sole independent coordinate is the position of the served nock.
    This keeps both string lengths and both moving tips exact throughout
    the draw. The limb has natural curvature even at full brace.
    """
    z=np.asarray(z)
    start=BRACE*vec3(s,1,1)
    nock=vec(0.,BOLT_Y,z)
    delta=start-nock
    d=norm(delta)
    normal=delta/d[...,None]
    length=(CORD**2-LIMB**2+d*d)/(2*d)
    across=np.sqrt(np.maximum(0.,CORD**2-length**2))
    tip=nock+normal*length[...,None]+np.cross(Y,normal)*(s*across[...,None])
    axis=unit(tip-start)
    turn=mat(axis*s,Y,np.cross(axis*s,Y))
    return tip,turn,basis(tip-nock,Y)

def stock(g):
    # A chamfered tiller flows into the cheek piece. The profile narrows
    # into a central groove ahead of the rolling nut.
    sections=np.array([[-.248,.033,.032,.028],[-.233,.033,.038,.027],
        [-.211,.034,.032,.023],[-.186,.039,.029,.021],[-.127,.049,.022,.019],
        [-.066,.064,.022,.020],[-.030,.068,.025,.023],[.009,.077,.026,.028],
        [.049,.074,.029,.029],[.137,.076,.026,.029],[.247,.078,.023,.028],
        [.379,.079,.022,.024],[.471,.076,.027,.026],[.536,.082,.019,.023],
        [.565,.083,.018,.018]])
    z,h,y,x=sections.T
    cut=np.array([[.63,1],[1,.71],[1,-.68],[.67,-1],[-.67,-1],[-1,-.68],
                  [-1,.71],[-.63,1],[.63,1]])
    shape=vec(cut[None,:,0]*x[:,None],h[:,None]+cut[None,:,1]*y[:,None],z[:,None])
    uu,vv=grid(8,len(z)-1)
    # Grain follows the actual world distance along the tiller.
    sheen=np.array([.83,1.02,.908,.94,1.02,.89,.96,.84,.807,.891,.97,1.03,.95,1.,.846])
    for first,last in ((0,7),(7,len(z)-1)):
        sl=slice(first,last+1)
        distance=(z[last]-z[sl,None])/(z[last]-z[first])
        xz=np.stack((uu[sl],np.broadcast_to(distance,uu[sl].shape)),-1)
        g.grid(shape[sl],'olive_wood',sheen[sl,None],uv=xz,closed=True)
    for i in (0,-1):
        g.grid(np.stack((shape[i],np.broadcast_to([0,h[i],z[i]],shape[i].shape))),
               'wood',reverse=i<0)
    # Blackened butt shoe, roll pin and engraved twin stock panels.
    g.block(BUTT+Z*.011,[.064,.081,.024],GUN,chamfer=.006)
    for dy in (-.026,.025):g.nail(BUTT+Y*dy,-Z,.008,GOLD)
    g.block([0,.035,-.226],[.060,.077,.009],GOLD)
    g.block([0,.072,.030],[.071,.062,.096],GUN)
    for s in (-1,1):
        g.block([s*.027,.076,.209],[.007,.050,.230],GUN)
        g.block([s*.031,.078,.209],[.004,.044,.215],GOLD)
        u,v=grid(22,4)
        p=vec(s*.0338,.078+.0358*(v-.5),.209-s*.210*(u-.5))
        g.label(p,'stock_inlay')
        # Two rolled guard rails frame the enamel. Keep both clear of the
        # trigger hook at its highest throw and the travelling rack.
        for j in (-1,1):
            g.block([s*.033,.078+j*.0190,.209],[.0026,.0015,.214],GOLD,chamfer=.00034)
        for j in (-1,1):
            g.block([s*.033,.078,.209+j*.1066],[.0025,.038,.00267],GOLD,chamfer=.00042)
        for z0,depth,radius in ((.0858,.0287,.0061),(.336,.026,.0074),
                                (.375,.024,.0074),(.530,.0224,.0074)):
            g.nail([s*depth,.077,z0],X*s,radius,GOLD)
        # A flush taper leaves the butt jewel, following the cut of the wood
        # on both sides. It nests beneath the trigger shoe at its other end.
        strand=np.array([-.213,-.203,-.186,-.166,-.127,-.094,-.066,-.030,-.017,-.014])
        h0=np.interp(strand,z,h)+np.array([.002,.003,.006,.009,.010,.006,.005,.009,.012,.011])
        x0=np.interp(strand,z,x)-.00034
        strand3=vec(s*x0,h0,strand)
        g.tube(strand3,[.0002,.0012,.00175,.00195,.0021,.0018,.0016,.0015,.0015,.0005],GOLD,8)
        g.nail([s*.022,.038,-.209],s*X,.0116,GOLD)
        g.nail([s*.0275,.038,-.209],s*X,.0066,BLUE)
        # Keep the cord plane free from the twin dark horn rails.
        g.block([s*.015,.103,.309],[.013,.010,.514],GUN)
        g.block([s*.020,.107,.312],[.003,.002,.507],RIM,chamfer=.0007)
        # The spanning rack returns inside these two cheek guides.
        g.block([s*.025,.048,.204],[.013,.016,.345],STEEL)
    # Trigger post through leather, low brass trigger bow and carved stirrup.
    with g.frame(rot=rx(12)):
        g.turn([(-.062,.012),(-.056,.013),(.038,.012),(.059,.017)],'wood',13,cap=True)
        g.grip(-.055,.043,.015,'hide:42271b','rope:83522c',8)
        g.band(-.056,.018,.009,GOLD)
    g.tube(path([[0,.045,.010],[0,.018,.027],[0,.016,.040],[0,.032,.054],[0,.047,.052]],12),
           .0031,'bronze',7)
    g.tube([[0,.049,.027],[0,.039,.033],[0,.027,.029]],.0032,STEEL,6)
    g.tube(path([[-.022,.069,.504],[-.048,.051,.539],[-.051,.047,.603],
                 [0,.039,.629],[.051,.047,.603],[.048,.051,.539],[.022,.069,.504]],21),
                 .0061,GUN,8)
    g.tube(path([[-.034,.045,.618],[0,.038,.63],[.034,.045,.618]],9),.0071,GOLD,7)
    # Raised rotating nut behind the bolt and the steel bow socket.
    g.rod([-.035,.095,.042],[.035,.095,.042],.017,STEEL,13)
    g.rod([-.045,.091,.482],[.045,.091,.482],.029,GUN,12)
    for s in (-1,1):
        g.nail([s*.035,.095,.042],X*s,.011,GOLD)
        g.rod([s*.027,.076,.486],[s*.027,.134,.486],.017,OX)
        g.nail([s*.027,.134,.486],Y,.014,GOLD)
        g.nail([s*.045,.091,.482],X*s,.020,GOLD)
        g.nail([s*.054,.091,.482],X*s,.012,BLUE)
        g.rod(PIVOT+X*s*.012,PIVOT+X*s*.036,.018,GUN)
        g.nail(PIVOT+X*s*.036,X*s,.015,GOLD)
        # The magazine cantilevers from behind the string stop. Its
        # front guides clear the serving and the fletching in flight.
        g.block([s*.030,.145,.125],[.005,.036,.084],STEEL)
        g.tube([[s*.027,.085,.022],[s*.027,.128,.025],[s*.028,.149,.047],
                [s*.029,.153,.115],[s*.019,.150,.344]],.0048,GUN,6)
        g.tube([[s*.028,.108,.023],[s*.029,.131,.030],[s*.027,.141,.060],
                [s*.028,.144,.084]],.0031,GOLD,6)
        for z in (.096,.157):g.nail([s*.033,.140,z],s*X,.006,GOLD)
    g.block([0,.162,.125],[.062,.010,.087],'wood')
    g.block([0,.169,.125],[.051,.005,.056],BLUE)
    g.nail([0,.171,.125],Y,.014,GOLD)
    for z in (.102,.151):
        g.block([0,.165,z],[.062,.010,.006],OX)
    for y in (.134,.148):
        g.rod([0,y,.050],[0,y,.384],.0057,'wood:ba8d58')
        g.rod([0,y,.354],[0,y,.395],.007,'iron')
        for s in (-1,1):
            g.block([s*.009,y,.071],[.011,.002,.036],'cloth:dbbc88')
    for z in (.264,.335):
        g.block([0,.154,z],[.041,.006,.009],OX)
        for s in (-1,1):g.block([s*.019,.140,z],[.006,.025,.009],GUN)
    # Rotational arrow wind rose beneath the sights.
    g.nail([0,.101,-.001],Y,.018,GOLD)
    g.nail([0,.108,-.001],Y,.011,BLUE)

def lever(g):
    # The forward grip is itself the long arm of the spanning lever.
    # Both cheeks turn about the same cross-pin beside the nut.
    for s in (-1,1):
        p=path([[s*.025,0,0],[s*.024,-.019,.023],[s*.017,-.035,.072],
                [.014+s*.013,-.018,.119],[.020+s*.008,.005,.153]],12)
        g.tube(p,.0078,GUN,8)
        g.nail([s*.024,-.012,.021],s*X,.009,GOLD)
    with g.frame(GRIP,rx(-7)):
        g.turn([(-.058,.011),(-.051,.012),(.042,.012),(.056,.016)],'wood',14,cap=True)
        g.grip(-.051,.047,.0156,'hide:603926','rope:b27746',8)
        g.band(-.046,.018,.009,GOLD)
        g.pearl([0,-.059,0],[.015,.008,.015],OX,10,5)
    for s in (-1,1):
        with g.frame(X*s*.035,rz(-90*s)):
            g.turn([(-.004,.021),(.008,.019)],GUN,14,cap=True)
            g.wire(.007,.016,.0028,GOLD,14)
            g.nail([0,.008,0],Y,.008,BLUE)
            for j in range(12):
                with g.frame(rot=ry(j*30)):
                    g.block([0,.002,.021],[.006,.008,.005],OX)

def prod(g,s):
    # Stacked horn and ash laminations recurve at the brass string hooks.
    u,v=grid(8,24)
    a=u*TAU
    k=v*LIMB
    center=.041*np.sin(v*pi)**1.45-.012*np.sin(2*v*pi)
    height=.020-.012*v+.004*np.sin(v*2*pi)
    width=.017-.010*v
    p=vec(s*k,height*np.sin(a),center+width*np.cos(a))
    g.grid(p,'brushed:534633',.92+.079*np.sin(a),closed=True,reverse=s<0)
    for sign in (-1,1):
        v=np.linspace(0,1,24)
        z=.041*np.sin(v*pi)**1.45-.012*np.sin(2*v*pi)
        h=.020-.012*v+.004*np.sin(v*2*pi)
        q=vec(s*v*LIMB,h*sign*.89,z)
        g.tube(q,.0037,GOLD if sign>0 else 'edge',6)
        g.tube(vec(s*v*LIMB,0,z+sign*(.017-.010*v)),.0034,BLUE,6)
    for v in (.12,.19,.72,.847,.953):
        h=.020-.012*v+.004*np.sin(v*2*pi)
        z=.041*sin(v*pi)**1.45-.012*sin(2*v*pi)
        with g.frame([s*v*LIMB,0,z],rz(-s*90)):
            g.band(0.,h+.0034,.009,OX if v!=.72 else GOLD,11,oval=(1.,(.022-.012*v)/(h+.0034)))
    g.pearl([s*LIMB,0,0],[.010,.010,.010],GOLD,9,5)
    g.nail([s*LIMB,.008,0],Y,.007,GUN)

def bolt(g):
    with g.frame(rot=rx(90)):
        g.turn([(0,.005),(.012,.0065),(.299,.0065),(.321,.0055)],'wood:b58550',10,cap=True)
        g.band(.009,.007,.010,OX)
        g.band(.309,.009,.022,GOLD)
        g.turn([(.317,.008),(.329,.014),(.344,.011),(.38,0)],'brushed:63727d',4)
        for s in (-1,1):
            for a,b,m in [(.028,.047,RED),(.047,.101,'cloth:efddb1')]:
                u,v=grid(2,4)
                y=a+(b-a)*v
                h=.026-.018*((y-.028)/.073)**1.89
                g.grid(vec(s*(.004+(h-.004)*u),y-.007*u,u*.001*s),m)

def moving(z,opening):
    tracks={}
    for k,s in (('R',-1),('L',1)):
        tip,spin,cord=mechanism(z,s)
        tracks['prod'+k]=spin
        tracks['cord'+k]=cord
    tracks['lever']=rx(opening)
    return tracks

def tiers(bundle):
    g=bundle.tier(1)
    for z in (-.175,-.148,-.109):
        h=np.interp(z,[-.186,-.127,-.066],[.039,.049,.064])
        width=np.interp(z,[-.186,-.127,-.066],[.021,.019,.020])
        ht=np.interp(z,[-.186,-.127,-.066],[.029,.022,.022])
        with g.frame([0,h,z],rx(90)):
            g.band(0,width+.003,.009,GOLD,12,oval=(1.,(ht+.003)/(width+.003)),bevel=.003)
    g.tube([[-.025,.038,-.205],[0,.006,-.190],[.025,.038,-.205]],.0047,OX,6)
    g=bundle.tier(2)
    for s in (-1,1):
        g.tube(path([[s*.018,.036,.436],[s*.038,.015,.454],
                     [s*.043,.032,.51],[s*.036,.047,.548]],12),.0049,GOLD,7)
        g.pearl([s*.039,.048,.493],[.011,.016,.017],BLUE,9,6)
        g.nail([s*.048,.048,.493],s*X,.007,GOLD)
    g=bundle.tier(3)
    for s in (-1,1):
        g.tube(path([[s*.021,.098,.048],[s*.036,.123,.056],[s*.045,.147,.110],
                    [s*.04,.147,.176],[s*.03,.133,.217]],13),.0046,GOLD,6)
        g.pearl([s*.041,.145,.099],[.008,.010,.011],AQUA,10,6)
        g.tube([[s*.028,.176,.095],[s*.013,.198,.078],[s*.006,.176,.109]],
               [.005,.003,.004],GOLD,7)
    g.pearl([0,.184,.108],[.010,.014,.011],AQUA,12,7)

def forge():
    b=Bundle('crossbow','r',TRIGGER)
    stock(b.parts['primary'])
    lever(b.component('lever',PIVOT))
    for k,s in [('R',-1),('L',1)]:
        tip,axis,cord=mechanism(NOCK_IN,s)
        prod(b.component('prod'+k,BRACE*vec3(s,1,1),axis),s)
        q=b.component('cord'+k,RELOAD,cord)
        q.rod(O,Y*CORD,.0019,'rope:d3be93',7)
        q.rod(O,Y*.034,.0031,'rope:673b29',7)
        q.rod(Y*(CORD-.024),Y*CORD,.0027,'rope:603629',6)
    block=b.component('serving',RELOAD)
    block.rod(-X*.012,X*.012,.004,'rope:704929',9)
    block.nail([0,.002,-.003],Y,.0039,GOLD)
    dog=b.component('claw',vec3(0,BOLT_Y-.023,NOCK_OUT))
    for s in (-1,1):
        dog.tube([[s*.0408,-.032,.012],[s*.0395,.007,.000],[s*.035,.012,-.004],
                  [s*.014,.013,-.013],[s*.010,.012,-.016]],.0039,GOLD,6)
        dog.block([s*.0408,-.033,.007],[.011,.026,.025],STEEL)
    bolt(b.component('bolt',RELOAD))
    tiers(b)
    for tag,q in [('weaponTip',MUZZLE),('weaponBase',BUTT),('muzzle',MUZZLE),
                  ('support',PIVOT+GRIP),('shield',BRACE)]:b.anchor(tag,q)
    b.anchor('leverGrip',GRIP,'lever')
    b.anchor('boltNock',O,'serving')
    return b
