"""Weapon progression. Each upgrade is forged onto the physical base weapon."""
from tailor import *
from weapons import original_props

GILT='brass:e4bb73'
RIM='brass:f3cd83'
WROUGHT='iron:949897'
CORD='rope:a97345'

def shaft(g,y0,y1,radius,iron,edge,oval=(1.,1.)):
    g.turn([(y0,radius*.83),(y0+.006,radius),(y1-.006,radius),(y1,radius*.86)],iron,12,oval=oval)
    for y in (y0+.007,y1-.007):
        g.band(y,radius+.002,.008,edge,12,oval)

def streamers(g,point,metal,cloth,scale=1.):
    with g.frame(point,scale=scale):
        g.pearl(O,[.008,.010,.008],metal,8,4)
        for s in (-1.,1.):
            p=np.array([[.0,0.,.0],[.002,-.012,-.022],[s*.01,-.029,-.04],
                        [s*.016,-.053,-.053],[s*.010,-.079,-.062],[s*.004,-.112,-.084]])
            p[:,1]*=.89 if s<0 else 1.15
            ribbon(g,p,[.008,.017,.018,.018,.015,.009],cloth,normal=X*s,depth=.0015)
            g.tube(p[-2:],.0025,metal,4)

def martim(g,tier,gem):
    if tier==1:
        shaft(g,.974,1.082,.021,WROUGHT,COPPER)
        g.braid(.988,1.070,.022,4,.0024,CORD,4)
        g.band(-.822,.020,.018,COPPER,12)
    elif tier==2:
        shaft(g,1.074,1.150,.0215,'bronze:ac703d',GILT)
        for s in (-1.,1.):
            g.tube([[.0,1.078,.013*s],[.007,1.109,.022*s],[0,1.148,.018*s]],.0037,GILT,5)
            g.pearl([0.,1.10,s*.021],[.008,.012,.004],gem,8,4)
        streamers(g,[0.,.99,-.019],GILT,'silk:9b2f27')
    else:
        # Broad, swept side lugs frame the old point without extending it.
        for s in (-1.,1.):
            x=np.array([.018,.051,.084,.095,.099])*s
            y=np.array([1.132,1.135,1.155,1.177,1.196])
            for h in [-1.,1.]:
                p=np.stack([vec(x,y-.026*(1.-abs(x)*10.),0),
                            vec(x,y,.008*h*(1.-abs(x)*10.)),vec(x,y+.014*(1-abs(x)*10.),0)])
                g.grid(p,GILT,reverse=s*h<0)
            g.tube([[s*.016,1.075,0],[s*.028,1.106,0],[s*.049,1.13,0]],
                   [.004,.006,.008],GILT,6)
        g.band(1.00,.025,.014,GILT,14)
        g.band(1.038,.024,.014,GILT,14)

def toxotes(g,tier,gem):
    # Only the grip and the stiffening plates beside it are rigid. Do not
    # cross the flexing horn or either of the two independently moving cords.
    if tier==1:
        for sign in (1,-1):
            g.band(sign*.095,.024,.028,'hide:6b4430',14,oval=(1.,1.12))
            g.band(sign*.107,.025,.006,'bronze:b28258',14,oval=(1.,1.1))
    elif tier==2:
        for sign in (1,-1):
            g.band(sign*.085,.026,.009,GILT,12,oval=(1.,1.10))
            g.pearl([0.,sign*.099,.027],[.013,.016,.007],GILT,8,5)
            g.pearl([0.,sign*.099,.032],[.008,.011,.004],gem,7,4)
    else:
        for sg in (-1.,1.):
            for s in (-1.,1.):
                g.tube([[s*.018,.081*sg,.016],[s*.027,.101*sg,.029],
                        [s*.021,.126*sg,.041],[s*.01,.154*sg,.047],[.0,.192*sg,.039]],
                       [.004,.006,.005,.003,.001],GILT,5)
            g.band(.111*sg,.025,.008,RIM,12)
        streamers(g,[-.023,-.105,-.003],GILT,'silk:71513d',.85)

def kandelaptes(g,tier,gem):
    if tier==1:
        shaft(g,.292,.433,.022,'bronze:a8794e',WROUGHT)
        g.braid(.315,.415,.023,4,.0021,'rope:bb8243',4)
    elif tier==2:
        shaft(g,.414,.492,.026,'bronze:b68142',GILT)
        for i in range(4):
            with g.frame(rot=ry(90*i)):
                g.tube([[0,.375,.021],[-.006,.425,.03],[0,.460,.044],[.006,.507,.044],[0,.54,.05]],
                       [.002,.005,.007,.005,.003],GILT,5)
                g.pearl([0,.465,.045],[.008,.011,.005],gem,7,4)
    else:
        for i in range(8):
            with g.frame(rot=ry(45*i)):
                g.tube([[0,.571,.077],[0,.592,.093],[0,.619,.106],[0,.646,.103],[0,.672,.095]],
                       [.005,.005,.004,.0025,.0005],RIM,5)
        g.wire(.6,.102,.0029,'brass:e1a347',24,5)
        g.studs(.6,.101,.005,8,gem,segments=5,rings=3)

def varangian(g,tier,gem):
    if tier==1:
        shaft(g,.747,.956,.021,'hide:543221',WROUGHT,oval=(1.,1.08))
        for s in [-1.,1.]:
            with g.frame(rot=ry(90*s)):
                g.tube([[0,.714,.018],[.001,.812,.023],[0,.98,.024],[0,1.096,.027]],
                       [.002,.005,.007,.005],WROUGHT,5)
                for y in [.794,.892,.978]:
                    g.pearl([0,y,.025],[.005,.005,.003],COPPER,6,3)
    elif tier==2:
        g.braid(.769,.937,.023,4,.0026,'bronze:cc9b58',5)
        for y,rad in [(.758,.024),(.901,.025),(1.057,.028)]:
            g.band(y,rad,.010,GILT,14)
        for s in [-1.,1.]:
            disc(g,[s*.032,1.165,-.004],.025,ry(90*s),GILT,gem,pins=5,detail=False)
    else:
        streamers(g,[.0,.914,-.023],RIM,'silk:822a27',1.43)
        # The gilded raven's beak and swept tail fit the poll of the axe.
        for s in [-1.,1.]:
            g.tube([[s*.026,1.138,-.011],[s*.022,1.163,-.043],[s*.01,1.17,-.078],[.0,1.147,-.101]],
                   [.008,.014,.011,.001],GILT,7)
            g.tube([[s*.027,1.20,-.013],[s*.021,1.193,-.049],[s*.01,1.17,-.078]],
                   [.006,.012,.011],GILT,6)
            g.pearl([s*.027,1.184,-.047],[.004,.006,.006],gem,7,4)
            for j in range(3):
                g.tube([[s*.021,1.17,.029],[s*.012,1.161+.009*j,.073],
                       [s*.009,1.138+.031*j,.13]], [.0025,.003,.001],RIM,5)

def spatharios(g,tier,gem):
    if tier==1:
        for y in [-.063,.064]:g.band(y,.0175,.008,'silk:315189',12)
        streamers(g,[0,-.091,-.026],COPPER,'silk:1d4385',.87)
    elif tier==2:
        for sg in [-1.,1.]:
            g.tube([[.0,.079,.049*sg],[.0,.081,.100*sg],[.0,.097,.126*sg],[.0,.122,.131*sg]],
                   [.008,.007,.005,.001],GILT,6)
            g.pearl([0,.060,sg*.121],[.013,.01,.011],gem,9,5)
            g.pearl([.022*sg,.087,.0],[.005,.011,.012],RIM,7,4)
        g.band(-.066,.019,.010,GILT,12)
    else:
        # Gilt fuller and a weathered guard side loop. The cutting edge and
        # the space occupied by the right hand remain untouched.
        for s in [-1.,1.]:
            t=np.linspace(.03,.822,19)
            z=-.137*t**2.65+.014*t
            g.tube(vec(s*(.0062-.0023*t),.099+.829*t,z-.004),
                   .00145,GILT,4)
            g.tube([[s*.02,.081,.0],[s*.017,.145,-.009],[s*.009,.194,.0]], [.004,.003,.001],GILT,5)
            disc(g,[s*.023,-.087,-.005],.014,ry(90*s),RIM,gem,pins=0,detail=False)

def melodos(g,tier,gem):
    if tier==1:
        shaft(g,.339,.447,.024,'bronze:aa734c',GILT)
        for i in range(3):
            with g.frame(rot=ry(120*i)):
                g.tube([[0,.438,.024],[0,.428,.031],[0,.402,.036]],.0025,GOLD,4)
                g.pearl([0,.399,.036],.008,'bronze:dfb977',7,4)
    elif tier==2:
        for i in range(4):
            with g.frame(rot=ry(90*i)):
                g.tube([[0,.432,.024],[0,.47,.04],[0,.494,.062],[0,.528,.073],[0,.56,.069]],
                       [.003,.006,.005,.006,.006],GILT,6)
                g.pearl([0,.504,.067],[.010,.016,.007],gem,8,4)
        g.band(.446,.028,.009,GILT,14)
    else:
        g.wire(.724,.107,.0055,RIM,24,5)
        for i in range(12):
            with g.frame(rot=ry(30*i)):
                p=[[0.,.605,.063],[0.,.644,.084],[0.,.667,.105],[0.,.689,.091],[0.,.719,.101]]
                g.tube(p,[.003,.005,.006,.004,.003],GILT,5)
                g.pearl([0.,.667,.106],[.008,.011,.007],gem if i%2 else RIM,6,4)

def alchemist(g,tier,gem):
    if tier==1:
        g.band(.317,.031,.021,'bronze:bc7949',14)
        g.band(.603,.047,.014,'bronze:e18c56',14)
        for i in range(6):
            with g.frame(rot=ry(60*i)):
                g.tube([[0.,.82,.052],[0.,.884,.064],[0.,.928,.065]],.0045,'bronze:de8950',5)
    elif tier==2:
        for j in [-1.,1.]:
            g.tube([[.035*j,.971,.049],[.054*j,.951,.082],[.069*j,.90,.096],[.081*j,.841,.092]],
                    [.019,.016,.011,.002],GILT,7)
            g.tube([[.057*j,.969,.037],[.078*j,.933,.059],[.107*j,.892,.071]],
                    [.013,.009,.002],COPPER,6)
        g.band(.86,.065,.013,GILT,18)
    else:
        for i in range(8):
            with g.frame(rot=ry(45*i)):
                g.tube([[0,.952,.060],[0,.979,.078],[0.,.991,.105],[0.,.977,.130]],
                       [.013,.014,.009,.001],RIM,6)
                g.pearl([.0,.974,.08],[.008,.012,.009],gem,7,4)
        g.band(.981,.075,.012,GILT,14)
        g.wire(1.192,.049,.004,RIM,20,5)

MAKERS=dict(martim=martim,toxotes=toxotes,kandelaptes=kandelaptes,
            varangian=varangian,spatharios=spatharios,melodos=melodos,alchemist=alchemist)

def arm(rack):
    grip=rack.manifest.get('primary') or original_props(rack.kind)['primary']
    for tier in [1,2,3]:
        with rack.piece('arm_'+str(tier),0,tier,grip['bone'],attach=grip) as g:
            MAKERS[rack.kind](g,tier,rack.stone)
