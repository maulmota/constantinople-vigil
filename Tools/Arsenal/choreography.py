"""Key poses for the seven weapon actions and a three-beat ultimate per class.

Angles are yaw, elevation, roll, all in degrees. Positions are the grip itself,
never the wrist bone. Contact marks are the first active frame of the fight.
"""
from dataclasses import dataclass
import numpy as np
from rigio import SOURCES

@dataclass(frozen=True)
class Move:
    name: str
    mark: dict
    keys: list

def times(w,a,r):
    return [round(v/1000,6) for v in (w,w+a,w+a+r)]

def make_action(name, msec, idle, loaded, connect, follow, *,
                crest=None,overshoot=None,guard=None,beats=None,upper=False):
    w,a,d=times(*msec)
    marks=dict(duration=d,contact=w,activeEnd=a,loop=False)
    if upper:
        marks["upper"]=True
    start=idle if guard is None else guard
    keys=[(0.,start),(.63*w,loaded),(w,connect)]
    if crest is not None:
        keys.append(((w+a)*.5,crest))
    if beats:
        keys.extend(beats)
    keys.append((a,follow))
    if overshoot is not None:
        keys.append((a+.28*(d-a),overshoot))
    keys.append((d,start))
    return Move(name,marks,keys)

def pose(hips,body,right,axis,left=(0,0,0),off=(0,0,0),span=0.):
    return np.array([*hips,*body,*right,*axis,*left,*off,span],float)

def edit(base,hips=None,body=None,right=None,axis=None,left=None,off=None,span=None):
    p=base.copy()
    for sl,val in [(slice(0,3),hips),(slice(3,7),body),(slice(7,10),right),
                   (slice(10,13),axis),(slice(13,16),left),(slice(16,19),off),(19,span)]:
        if val is not None:
            p[sl]=val
    return p

#                              Hips x,y,z     hip yaw, pitch, chest yaw, bank
A=pose((-.018,.845,-.014),(-10,14,-18,-4),(-.218,1.025,.358),(59,37,-64),span=.43)
AG=pose((-.036,.785,.012),(-7,22,-13,-6),(-.19,1.20,.463),(81,16,-81),span=.476)
AH=pose((.025,.835,-.035),(-14,1,-25,3),(-.20,1.474,.328),(46,66,-40),span=.37)
S=pose((-.024,.858,-.043),(17,11,19,6),(-.302,1.077,.444),(-31,39,15),
       (.247,1.155,.378),(2,78,-26))
SG=pose((.02,.797,.017),(6,17,-9,0),(-.184,1.186,.429),(14,60,26),
        (.107,1.264,.541),(-12,88,4))
SH=pose((-.056,.792,-.112),(-16,14,-35,6),(-.403,1.242,.148),(-12,13,44),
        (.116,1.314,.437),(-15,80,14))
B=pose((.028,.883,-.004),(-4,5,-8,0),(-.331,1.086,.328),(-17,61,9),
       (.239,1.172,.365),(10,78,-17))
BG=pose((.014,.814,.012),(3,13,6,-2),(.069,1.213,.476),(34,59,5),
        (-.042,1.094,.35),(-19,78,-32))
BH=pose((-.033,.824,-.042),(-9,2,-30,6),(-.37,1.57,.28),(-14,75,36),
        (.197,1.227,.484),(8,69,-28))
F=pose((-.029,.813,-.039),(-15,16,-27,-4),(-.263,1.008,.232),(31,21,-52),span=.446)
FG=pose((-.026,.771,.028),(-19,21,-34,-3),(-.235,1.144,.394),(67,9,-32),span=.435)
FH=pose((-.05,.787,-.1),(-17,4,-33,-5),(-.233,1.042,.164),(13,37,-51),span=.403)
REST=dict(varangian=A,spatharios=S,melodos=B,alchemist=F)
GUARD=dict(varangian=AG,spatharios=SG,melodos=BG,alchemist=FG)
CHARGE=dict(varangian=AH,spatharios=SH,melodos=BH,alchemist=FH)

def axe_moves():
    # Lead with the hip, then the hands. In a broad cross-body pass the
    # lower hand comes in and the upper hand slides towards its inner binding.
    left=pose((.07,.806,-.014),(14,13,28,-5),(.027,1.127,.344),(81,21,-79),span=.414)
    right=pose((-.06,.781,.046),(-11,27,-24,5),(.129,1.052,.388),(-59,-10,-99),span=.35)
    mid=pose((.016,.799,.093),(-12,22,-22,-8),(-.131,1.071,.385),(6,-4,-89),span=.349)
    recover=edit(A,hips=(-.015,.805,.0),body=(-15,12,-35,4),
                 right=(-.076,1.136,.455),axis=(-45,6,-83),span=.319)
    yield make_action("axe_1",(300,140,310),A,
        edit(left,axis=(94,34,-66),right=(-.11,1.187,.366),span=.400),
        edit(left,axis=(67,14,-74),right=(-.09,1.105,.446)),recover,
        crest=edit(mid,body=(-12,13,-22,-6),right=(-.175,1.112,.488),axis=(2,1,-87),span=.324),
        overshoot=edit(recover,axis=(-57,2,-89),right=(-.036,1.128,.414)))
    # Shorten the leading grip on the backhand, keeping the rear elbow on
    # its own side of the ribs during the reversal.
    loaded=edit(A,hips=(-.041,.814,.021),body=(-15,17,-33,2),
                right=(-.035,1.002,.414),axis=(-46,38,65),span=.333)
    connect=edit(loaded,axis=(-57,13,73),right=(.018,1.048,.433))
    backhand=edit(A,hips=(.006,.81,.086),body=(12,18,12,-3),
                  right=(-.131,1.071,.430),axis=(3,2,83),span=.351)
    follow=edit(left,right=(-.056,.974,.42),axis=(66,-12,92),span=.399)
    yield make_action("axe_2",(270,120,320),A,loaded,connect,follow,crest=backhand,
        overshoot=edit(follow,axis=(78,-18,79)))
    drop=pose((.015,.712,.121),(-15,46,-14,-5),(-.11,.748,.539),(5,-27,-7),span=.355)
    downwind=edit(AH,body=(-10,-5,-18,0),right=(-.144,1.467,.314),axis=(10,78,-10))
    yield make_action("axe_3",(370,140,410),A,downwind,
        edit(mid,axis=(9,9,-21),right=(-.102,1.114,.395)),
        drop,crest=edit(drop,axis=(5,-19,-11),right=(-.093,.876,.499)),
        overshoot=edit(drop,right=(-.102,.794,.54),axis=(3,-26,-7)))
    yield make_action("axe_heavy",(520,170,520),A,AH,
        edit(AH,body=(15,8,22,-8),right=(-.112,1.307,.344),axis=(83,35,-57)),
        edit(right,right=(.109,.887,.398),axis=(-69,-22,-72)),
        crest=edit(mid,axis=(0,0,-53),right=(-.104,1.101,.398)),
        overshoot=edit(right,right=(.175,.839,.379),axis=(-72,-16,-65)))
    shove=edit(AG,hips=(.007,.767,.114),body=(0,32,0,-2),right=(-.231,1.188,.755),axis=(87,6,-86))
    yield make_action("haft_check",(190,90,310),A,edit(AG,right=(-.191,1.19,.34)),
                      shove,edit(shove,axis=(94,5,-85),right=(-.242,1.144,.752)),guard=AG)
    # Carry the head low, just inside the 1.65 m charge corridor. Roll
    # through the opposite shoulder as the cutting edge sweeps up through
    # centre, leaving both wind-up and follow-through visible from behind.
    low=edit(AG,hips=(-.016,.723,.045),body=(-6,30,6,-8),
             right=(-.218,.904,.469),axis=(68,-18,-46),span=.448)
    yield make_action("keel_splitter",(210,350,340),A,low,edit(low,axis=(62,-13,-43)),
        edit(AH,axis=(-21,50,-40),right=(-.16,1.209,.396)),
        crest=edit(low,axis=(42,0,-23),right=(-.187,.993,.471),
                   body=(-10,29,-7,-3),span=.41))
    brace=edit(AG,hips=(-.019,.74,-.026),body=(-6,23,-9,-3),right=(-.193,1.111,.319),axis=(87,16,-81))
    yield make_action("iron_oath",(320,17,170),A,edit(AG,right=(-.141,1.272,.457)),
                      brace,edit(brace,right=(-.194,1.097,.318)))
    yield make_action("shipbreaker",(730,150,520),A,edit(downwind,right=(-.113,1.557,.28),axis=(4,91,0)),
        edit(drop,hips=(.017,.715,.119),axis=(4,-24,-4)),drop,overshoot=edit(drop,axis=(4,-23,-4)))
    yield make_action("execute",(420,120,480),A,downwind,edit(drop,axis=(3,-12,-12)),drop,
                      overshoot=edit(drop,axis=(0,-17,-9)))

def sabre_moves():
    # The offhand guards the face outside the active cutting plane.
    wide=pose((-.05,.814,-.036),(-14,10,-30,7),(-.428,1.25,.422),(-64,22,77),
              (.216,1.024,.299),(21,77,-18))
    cross=pose((.076,.8,.078),(23,21,43,-6),(.23,1.247,.549),(55,-12,84),
               (.35,.917,.156),(61,64,-24))
    mid=pose((.015,.79,.117),(23,24,39,-3),(-.04,1.253,.829),(0,0,82),
             (.316,.979,.146),(57,75,-13))
    yield make_action("sabre_1",(130,90,190),S,edit(wide,axis=(-86,41,59)),wide,cross,crest=mid,
                      overshoot=edit(cross,right=(.264,1.09,.464),axis=(69,-16,75)))
    start=edit(cross,right=(.187,1.17,.526),axis=(61,-14,-81))
    yield make_action("sabre_2",(150,80,170),S,edit(start,axis=(76,-9,-47)),start,
        edit(wide,axis=(-68,17,-99),right=(-.458,1.249,.467)),
        crest=edit(mid,axis=(0,-3,-85)))
    yield make_action("sabre_3",(200,100,240),S,
        edit(wide,hips=(-.081,.745,-.047),right=(-.401,.889,.333),axis=(-81,-34,40)),
        edit(wide,right=(-.413,.919,.481),axis=(-73,-30,98)),
        edit(cross,axis=(68,36,111),right=(.251,1.482,.465)),crest=edit(mid,axis=(0,8,120)))
    thrust=edit(mid,hips=(.042,.75,.184),body=(21,27,51,-2),right=(-.021,1.229,1.004),axis=(0,5,49))
    yield make_action("sabre_heavy",(360,110,350),S,SH,
        edit(thrust,right=(-.158,1.153,.827)),thrust,overshoot=edit(thrust,right=(.008,1.17,.978)))
    shove=edit(SG,hips=(.029,.79,.081),body=(-14,26,-29,0),left=(.097,1.17,.832),off=(-6,85,0),
               right=(-.281,1.196,.276),axis=(-19,61,19))
    yield make_action("buckler_check",(130,70,220),S,edit(SG,left=(.181,1.26,.403)),shove,
                      edit(shove,left=(.063,1.229,.881)),guard=SG)
    # Accelerate through the lunge. At the first active frame the point has
    # cleared the guard, then an extra half-step puts weight behind the hit.
    quick=edit(S,hips=(-.012,.840,.017),body=(19,18,27,3),
               right=(-.197,1.122,.655),axis=(-1,-6,81),left=(.257,1.082,.300))
    drive=edit(thrust,axis=(6,-12,104),body=(22,27,48,-4),right=(-.035,1.176,.925))
    yield make_action("needle_step",(90,260,230),S,S*.47+quick*.53,quick,
                      edit(drive,axis=(3,-10,108),body=(24,29,49,-4)),crest=drive)
    yield make_action("mirror_guard",(100,550,180),S,edit(SG,axis=(49,41,82)),SG,
        edit(SG,right=(-.261,1.31,.489),axis=(33,58,84),off=(16,72,11)),
        crest=edit(SG,axis=(59,43,64),left=(.034,1.326,.513)))
    yield make_action("silk_cut",(260,730,280),S,edit(wide,axis=(-84,42,67)),wide,
        edit(cross,axis=(48,21,83)),beats=[
        (.303,mid),(.36,cross),(.51,edit(start,axis=(72,-4,14))),(.59,start),
        (.634,edit(mid,axis=(3,2,-84))),(.68,edit(wide,axis=(-56,-4,-87))),
        (.812,edit(wide,axis=(-69,-31,-22),right=(-.372,.907,.4))),
        (.92,edit(wide,axis=(-54,-18,86),right=(-.372,.93,.44))),
        (.956,edit(mid,axis=(4,4,97)))])
    yield make_action("execute",(420,120,480),S,edit(SH,axis=(-22,52,57)),
                      edit(thrust,axis=(-7,-11,34)),edit(thrust,axis=(4,-25,49)))

def mace_moves():
    right=pose((-.024,.827,-.034),(-15,17,-23,8),(-.462,1.254,.461),(-56,19,-13),
               (.207,1.08,.282),(18,73,-39))
    left=pose((.046,.803,.047),(24,23,40,-5),(.216,1.06,.508),(54,-17,58),
              (.352,1.184,.197),(47,61,-29))
    mid=pose((.021,.813,.09),(19,18,38,-5),(-.07,1.217,.761),(0,-2,37),
             (.314,1.105,.201),(39,66,-36))
    yield make_action("mace_1",(210,100,270),B,edit(right,axis=(-72,54,22)),right,left,crest=mid)
    yield make_action("mace_2",(190,100,270),B,edit(left,axis=(69,1,39)),left,
                      edit(right,axis=(-68,23,-38)),crest=edit(mid,axis=(7,5,34)))
    down=edit(mid,hips=(.02,.657,.153),body=(19,55,35,-7),right=(0,.546,.739),axis=(-3,-41,12),
              left=(.306,1.029,.218),off=(18,81,-17))
    yield make_action("mace_3",(300,110,350),B,BH,edit(mid,axis=(-21,8,28)),
                      down,overshoot=edit(down,right=(-.012,.576,.731)))
    yield make_action("mace_heavy",(450,130,430),B,edit(BH,axis=(2,92,18)),
        edit(down,right=(-.011,.62,.696),axis=(0,-38,14)),down,overshoot=edit(down,axis=(-5,-33,20)))
    shove=edit(BG,hips=(.045,.773,.065),body=(-16,28,-39,-2),left=(.048,1.247,.776),off=(1,124,-14),
               right=(-.326,1.173,.257),axis=(-21,78,17))
    yield make_action("bell_check",(180,80,260),B,edit(BG,off=(-15,91,-4)),shove,
                      edit(shove,off=(1,142,-21)),guard=BG)
    yield make_action("peal",(250,120,300),B,edit(B,left=(.305,1.531,.281),off=(17,42,-64)),
                      shove,edit(shove,left=(.076,1.184,.697),off=(8,169,-13)))
    high=edit(B,hips=(.021,.905,.02),body=(-4,-7,-9,6),left=(.131,1.901,.133),off=(31,86,-27),
              right=(-.286,1.083,.381),axis=(-15,53,25))
    yield make_action("vespers",(400,17,220),B,edit(high,left=(.296,1.68,.248)),high,
                      edit(high,off=(36,91,-29)),overshoot=edit(high,left=(.153,1.852,.18)))
    # Incline the two cups together. Their rims touch on the first pulse.
    united=edit(B,hips=(.021,.788,.05),body=(16,18,23,1),
                right=(-.365,1.021,.432),axis=(66,20,33),
                left=(.31,1.425,.665),off=(17,88,-6))
    yield make_action("great_bell",(640,17,450),B,edit(BH,left=(.309,1.51,.549)),united,
                      edit(united,axis=(68,19,28)),overshoot=edit(B,left=(.38,1.497,.539)))
    yield make_action("execute",(420,120,480),B,BH,edit(down,axis=(-5,-13,16)),down)

def fire_moves():
    pump=edit(FG,hips=(-.02,.788,.056),body=(-17,23,-34,-3),right=(-.126,1.201,.283),axis=(3,0,-39),span=.456)
    for i,(w,a,r) in enumerate([(170,70,210),(150,70,210),(250,90,330)],1):
        h=1.201+i*.011
        load=edit(F,right=(-.197,h-.088,.181),axis=(14-i*3,8+2*i,-56),span=.40)
        recoil=edit(pump,right=(-.174,h,.173),axis=(3,3+3*i,-43),span=.503)
        yield make_action(f"jet_{i}",(w,a,r),F,load,pump,recoil,upper=True)
    throw=edit(pump,axis=(2,17,-44),right=(-.156,1.13,.263))
    yield make_action("fire_pot",(420,70,450),F,FH,throw,
                      edit(throw,axis=(4,34,-56),right=(-.174,1.121,.186)),upper=True)
    stock=edit(F,hips=(.015,.792,.104),body=(17,27,23,-5),right=(-.141,1.12,.68),axis=(112,8,-59),span=.401)
    yield make_action("stock_check",(180,100,260),F,edit(FG,axis=(57,14,-22)),stock,
                      edit(stock,axis=(130,15,-62)),guard=FG)
    yield make_action("brine",(230,130,250),F,edit(F,axis=(-18,9,-49)),
                      edit(pump,axis=(-17,-4,-48)),edit(pump,axis=(27,-6,-85)),upper=True)
    lit=edit(FH,hips=(-.068,.867,-.028),body=(-6,7,-16,-10),right=(-.231,1.126,.335),
             axis=(24,58,-33),span=.408)
    yield make_action("flashpoint",(360,17,280),F,edit(lit,axis=(28,42,-38)),lit,
                      edit(lit,right=(-.237,1.147,.345)),overshoot=edit(lit,axis=(24,39,-32)))
    moments=[]
    for n in range(12):
        time=.47+n*.2
        if n:
            moments.append((time,edit(pump,axis=(2,1.7*np.sin(n),-42))))
        moments.append((time+.067,edit(pump,axis=(4,4,-48),right=(-.15,1.18,.211),span=.493)))
    yield make_action("wildfire",(470,2400,320),F,FH,pump,edit(pump,axis=(4,3,-49)),beats=moments,upper=True)
    yield make_action("execute",(420,120,480),F,FH,edit(pump,axis=(1,-13,-43)),edit(pump,axis=(1,-21,-43)))

MOVES={"varangian":axe_moves,"spatharios":sabre_moves,"melodos":mace_moves,"alchemist":fire_moves}

def extra(kind):
    guard=GUARD[kind]
    ready=REST[kind]
    heavy=CHARGE[kind]
    rhythm=dict(varangian=2.7,spatharios=2.25,melodos=3.1,alchemist=2.42)[kind]
    settle=guard.copy();settle[[1,8,14]]+=[.008,.013,.007]
    load=heavy.copy();load[[1,8,14]]+=[-.01,.009,-.006]
    yield Move("guard",dict(duration=rhythm,loop=True),
               [(0,guard),(rhythm*.49,settle),(rhythm,guard)])
    yield Move("charge",dict(duration=1.48,loop=True,loopStart=.9),
               [(0.,ready),(.54,heavy),(.9,load),(1.18,heavy),(1.48,load)])
    for name,w,a,b,end in (("guard_hit",.08,.15,.36,guard),("perfect_guard",.125,.186,.42,guard),
                            ("guard_break",.12,.29,.84,ready)):
        recoil=guard.copy()
        if name=="guard_break":
            recoil[[1,4,7,8,9,13,14,15]]+=[-.093,-28,-.12,.136,.02,.134,.159,-.046]
            recoil[11]+=36.
        else:
            sign=1 if name=="perfect_guard" else -1
            recoil[[1,4,8,9,14,15]]+=[-.048,sign*7,-.023,.092*sign,.019,.091*sign]
        yield Move(name,dict(duration=b,loop=False,contact=w,activeEnd=a),
                   [(0.,guard),(w,recoil),(a,guard*.22+recoil*.78),(b,end)])
