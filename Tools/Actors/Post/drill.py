"""The Pilgrim's removable counterstroke mechanism. Metres, Y up, Z forward.

A turntable drives yaw. The curved heel runs in a fork below the drum, so the
pitch axis passes through the same point without putting a shaft through the
painted target. Two real sliding tubes and a folding knuckle park the bolster.
"""
import json
import struct
from math import sin, cos, pi, tau
import numpy as np
from scipy.interpolate import PchipInterpolator
from studio import rot, vec, linear, curve, unit

IRON='Blackened iron'; BRONZE='Aged bronze'; GOLD='Bright brass'
WOOD='Oiled cedar'; HIDE='Oxhide'; CORD='Laid rope'; CLOTH='Linen'
DARK=linear('45251c'); TAN=linear('a05832'); TEAL=linear('294958')
IVORY=linear('ffecc4'); MADDER=linear('d02b20'); WINE=linear('761c17')
FORWARD=rot(90); ACROSS=rot(z=-90)
O=np.array([0.,1.15,0.])
# A cranked spar clears the face on the overhead. Only the hardware sits
# outboard. The pitch and yaw axes, knuckle and pad stay on the stroke line.
OUTBOARD=-.228
S=O+[OUTBOARD,0,0]
KNUCKLE=1.50
REACH=2.55
PARK=.00001
STROKE=.318
HEEL=.486
FOLD=104.
STOW=-74.
PIVOT=O+[0,0,KNUCKLE]

def park(file):
    """Author a GLB rest override, keeping the skin bind full-size for LODs.

    The common exporter stores identity bind rotations and scales. The actor
    reader already separates node rest TRS from inverse bind (as for arrows).
    Change just the node's default scale. No changes to old tracks or binary.
    """
    raw=file.read_bytes()
    length,kind=struct.unpack_from('<II',raw,12)
    assert kind==0x4e4f534a and raw[:4]==b'glTF'
    node=json.loads(raw[20:20+length])
    mount=next(b for b in node['nodes'] if b['name']=='drill_mount')
    mount['scale']=[PARK]*3
    header=json.dumps(node,separators=(',',':')).encode()
    header+=b' '*(-len(header)%4)
    tmp=file.with_suffix('.glb.tmp')
    with tmp.open('wb') as out:
        out.write(struct.pack('<4sIIII',b'glTF',2,len(raw)-length+len(header),len(header),kind))
        out.write(header)
        out.write(memoryview(raw)[20+length:])
    tmp.replace(file)

def rig(s):
    s.bone('drill_mount','root',O)
    s.bone('drill_yaw','drill_mount',O)
    s.bone('drill_pitch','drill_yaw',O)
    s.bone('drill_mid','drill_pitch',S+[0,0,.798])
    s.bone('drill_slide','drill_mid',S+[0,0,1.116])
    s.bone('drill_pad','drill_slide',PIVOT)
    s.bone('drill_sleeve','drill_pad',PIVOT+[0,0,.118])
    s.socket('drillAxle','drill_pitch')
    s.socket('drillTip','drill_pad',[0,0,REACH-KNUCKLE])

def key(*pairs):
    return PchipInterpolator(*zip(*pairs))

def animate(s):
    # All the visible moving parts retain their size. Only the madder cover
    # changes length: it unrolls along the bolster from its leather cuff.
    def pose(yaw=STOW,raise_by=0,extension=0,fold=FOLD,cover=0):
        slide=-STROKE*(1-extension)
        cuff=.55+.45*min(1.,cover*6.)
        return {'drill_mount':(0,0,0,0,0,0,1,1,1),
                'drill_yaw':(0,yaw,0),'drill_pitch':(-raise_by,0,0),
                'drill_mid':(0,0,0,0,0,slide),'drill_slide':(0,0,0,0,0,slide),
                'drill_pad':(fold,0,0),
                'drill_sleeve':(0,0,0,0,0,0,cuff,cuff,.004+.996*cover)}
    # Match the standing pell's cloth motion exactly without altering idle.
    _,mark,times,tracks=next(c for c in s.actions if c[0]=='idle')
    s.clip('post_ready',mark['duration'],lambda t,u:pose(),loop=True,fps=24)
    assert np.array_equal(times,s.actions[-1][2])
    s.actions[-1][3].extend(tracks)
    # The active interval contains NINE inclusive samples, not nine angular
    # increments. A little travel either side lets the ratchet catch and settle.
    wind=key((0,STOW),(14,-78),(36,-70),(53,-76),(65,-74),(69,-72),(71,-65),(72,-55))
    recover=key((80,55),(81,64),(84,70),(89,66),(96,68),(113,66),(151,-76),(165,STOW))
    out=key((0,0),(6,0),(25,.91),(31,1),(88,1),(112,0),(165,0))
    fold=key((0,FOLD),(3,FOLD),(19,12),(26,0),(91,0),(110,99),(119,107),(138,107),(151,FOLD),(165,FOLD))
    dip=key((0,0),(113,0),(122,-7),(136,-7),(150,0),(165,0))
    def sweep(t,u):
        n=round(t*60)
        yaw=wind(n) if n<72 else recover(n) if n>80 else -55+(n-72)*13.75
        return pose(float(yaw),float(dip(n)),float(out(n)),float(fold(n)))
    s.clip('post_sweep',165/60,sweep,contact=72/60,active=9/60,fps=60)
    # Raise on the outboard side before lining up. The last ten frames fall
    # into the stop. A short rebound clears the player before folding away.
    yaw=key((0,STOW),(10,STOW),(26,-24),(36,0),(84,0),(90,-19),(108,-60),(124,STOW),(181,STOW))
    lift=key((0,0),(4,0),(18,42),(30,54),(46,57),(58,55),(70,58),(75,53),
             (80,32),(83,9.2),(84,0),(87,1.7),(90,1.1),(96,9),(102,6),(118,2),(127,0),(181,0))
    distance=key((0,0),(5,0),(26,1),(87,1),(112,0),(181,0))
    bend=key((0,FOLD),(2,FOLD),(17,14),(24,0),(103,0),(120,92),(129,FOLD),(181,FOLD))
    signal=key((0,0),(3,0),(17,1),(96,1),(114,0),(181,0))
    def overhead(t,u):
        n=round(t*60)
        return pose(*(float(k(n)) for k in (yaw,lift,distance,bend,signal)))
    s.clip('post_overhead',181/60,overhead,contact=84/60,active=1/60,fps=60)

def pin(s,b,p,r,width):
    """Peened cross-pin with two dark washers and inset brass heads."""
    x,y,z=p
    s.lathe(IRON,[(-width,r*.5),(-width*.96,r*.67),(width*.96,r*.67),(width,r*.5)],
            b,12,.84,p,ACROSS)
    for side in [-1,1]:
        A=rot(z=-90*side)
        tip=[x+side*width,y,z]
        s.lathe(BRONZE,[(-.014,r*.84),(-.01,r),(.003,r),(.008,r*.82),(.009,r*.51)],
                b,14,1.,tip,A)
        s.lathe(GOLD,[(.007,r*.52),(.012,r*.53),(.016,r*.36),(.016,.0)],b,8,.93,tip,A)

def bearing(s):
    # Stator below the sleeve ends. The iron spindle and revolving bronze
    # bearing sit below the sun, leaving the target free for the ordinary hits.
    b='drill_mount'
    s.lathe(IRON,[(.747,.109),(.75,.183),(.756,.195),(.821,.195),(.827,.18),(.827,.139)],b,28)
    for y in [.759,.815]:
        s.ring(BRONZE,[0,y,0],.194,.194,.006,b,28,5)
    b='drill_yaw'
    s.lathe(BRONZE,[(.768,.188),(.771,.21),(.779,.215),(.798,.215),(.805,.206),(.806,.19)],b,28)
    for a in np.linspace(0,tau,14,endpoint=False):
        s.oval(GOLD,[.213*sin(a),.788,.213*cos(a)],[.007,.009,.007],b,7,4,.84)
    # Each fork cheek supports the moving concentric rail at two guide pins.
    for side in [-1,1]:
        x=OUTBOARD+.092*side
        path=curve([[x*.52,.787,.127],[x*.87,.788,.249],[x,.822,.425],[x,.91,.486],
                    [x,1.004,.49],[x,1.108,.49]],15)
        s.sweep(IRON,path,.031,b,.92,n=8,r2=.037,axis=[1,0,0],uvscale=(.5,1.6),cap=True)
        s.sweep(BRONZE,path+[side*.027,0,0],.008,b,n=6,r2=.02,axis=[1,0,0],cap=True)
        s.sweep(GOLD,path[1:-2]+[side*.034,0,0],.0034,b,.87,n=5)
    for angle in [-11,-5]:
        a=np.radians(angle)
        pin(s,b,S+[0,HEEL*sin(a),HEEL*cos(a)],.034,.126)
    # Quadrant, centred on the actual pitch joint. The two cheeks keep the
    # slotted tail captive through the whole elevation range, including 58°.
    b='drill_pitch'
    a=np.radians(np.linspace(-72,4,24))
    for side in [-1,1]:
        for r in [HEEL-.022,HEEL+.022]:
            p=S+vec(np.full_like(a,side*.042),r*np.sin(a),r*np.cos(a))
            s.sweep(BRONZE,p,.014,b,.94,n=7,r2=.013,axis=[1,0,0],cap=True)
            if r>HEEL:
                s.sweep(GOLD,p+[side*.012,0,0],.0038,b,.86,n=5)
        for t in [a[0],a[-1]]:
            p=S+np.array([[side*.042,r*sin(t),r*cos(t)] for r in (HEEL-.028,HEEL+.028)])
            s.sweep(IRON,p,.016,b,n=7,cap=True)
    pin(s,b,S+[0,0,HEEL],.049,.079)

def spar(s):
    # The sliding ferrules always retain at least 53 mm of overlap.
    def turn(m,rows,b,shade=1.,n=16):
        s.lathe(m,rows,b,n,shade,S,FORWARD,(.82,1.9))
    for i,(b,start,stop,r) in enumerate([('drill_pitch',.463,.858,.072),
              ('drill_mid',.798,1.176,.057),('drill_slide',1.116,1.500,.043)]):
        turn(WOOD,[(start,.001),(start,r*.79),(start+.021,r),(stop-.026,r*.94),(stop,r*.86),
                   (stop,.001)],b,1 if i!=1 else .81,12)
        if i==0:
            turn(IRON,[(.431,.018),(.438,.065),(.478,.084),(.532,.084),(.553,.073)],b)
            turn(BRONZE,[(.528,.081),(.538,.087),(.552,.087),(.560,.073)],b)
        edge=stop-.011
        turn(BRONZE,[(edge-.051,r*.95),(edge-.043,r+.008),(edge-.011,r+.008),
                     (edge-.005,r+.013),(edge+.009,r+.013),(edge+.012,r*.8)],b)
        turn(IRON,[(edge-.037,r+.009),(edge-.015,r+.009)],b)
        for a in range(6):
            t=a*tau/6
            s.oval(GOLD,S+[(r+.009)*sin(t),(r+.009)*cos(t),edge-.026],[.006]*3,b,7,4,.91)
    # The little transverse stock returns the hinge pin to the strike line.
    elbow=PIVOT+[OUTBOARD,0,-.062]
    path=curve([elbow+[0,0,-.032],elbow+[0,0,.026],PIVOT+[-.17,0,-.002],
                PIVOT+[-.095,0,0],PIVOT+[-.062,0,0]],12)
    s.sweep(IRON,path,.044,'drill_slide',.96,10,r2=.038,axis=[0,1,0],cap=True)
    for side in [-1,1]:
        s.sweep(BRONZE,path+[0,side*.038,0],.009,'drill_slide',1,7,r2=.024,axis=[0,1,0],cap=True)
    s.lathe(BRONZE,[(1.444,.049),(1.483,.058),(1.509,.047),(1.519,.024),(1.521,0)],
            'drill_slide',14,1.,S,FORWARD)
    s.ring(GOLD,S+[0,0,1.486],.055,.055,.005,'drill_slide',16,5,1.,FORWARD)
    for side in [-1,1]:
        x=side*.064
        s.sweep(IRON,[O+[x*.47,0,1.431],O+[x,0,1.464],PIVOT+[x,0,0],PIVOT+[x,0,.015]],
                [.024,.023,.023,.012],'drill_slide',.81,8,r2=[.028,.042,.043,.032],axis=[1,0,0],cap=True)
    pin(s,'drill_slide',PIVOT,.046,.086)
    b='drill_pad'
    s.lathe(BRONZE,[(-.033,.012),(-.024,.04),(.01,.051),(.081,.046),(.088,.077),(.113,.085)],
            b,16,1.,PIVOT,FORWARD)
    s.lathe(HIDE,[(.068,.049),(.078,.079),(.093,.101),(.137,.11),(.152,.105)],b,20,DARK,PIVOT,FORWARD)
    for z,r in [(.092,.099),(.111,.107),(.131,.109)]:
        s.ring(CORD,PIVOT+[0,0,z],r,r,.007,b,20,6,.92,FORWARD)

def bolster(s):
    # Bound, soft-ended stuffed linen with three swollen bays. Geometric
    # compression at the bands remains legible when individual stitches fade.
    b='drill_pad'
    rows=np.array([(.100,.034),(.124,.101),(.145,.118),(.181,.136),(.23,.14),
        (.321,.143),(.372,.136),(.392,.122),(.41,.122),(.433,.14),(.509,.146),(.591,.149),
        (.654,.14),(.682,.123),(.704,.123),(.735,.139),(.81,.146),(.893,.144),(.93,.137),
        (.956,.123),(.979,.112),(1.011,.089),(1.034,.062),(1.047,.029),(1.05,.0)])
    def cover(j,red):
        # A madder safety cover lives in the gather behind the first bay.
        # The end button and binding remain soft even during an overhead.
        profile=rows[1:-1].copy() if red else rows.copy()
        rise=.006 if red else 0.
        z=profile[:,0,None]; radius=profile[:,1,None]+rise
        a=np.linspace(0,tau,33)[None,:]
        puckering=(.0039*np.sin(a*11+.67*z)+.0028*np.cos(a*17-z*.98)+.0023*np.sin(6*a+z*4))
        cinch=sum(np.exp(-((z-loc)/.046)**2) for loc in (.15,.4,.693,.96))
        r=radius+(.23+.77*cinch)*puckering*np.minimum(radius/.06,1.)
        mat=MADDER if red else IVORY
        # Longitudinal warp, no generated light or world-space gradient.
        p=PIVOT+vec(r*np.sin(a),-r*np.cos(a),z)
        uv=np.stack(np.broadcast_arrays(a/tau*2.4,1-z*2.55),-1)
        s.net(CLOTH,p,j,mat*(1-.16*cinch[...,None]),uv)
        for z,r in [(.401,.122),(.693,.123),(.958,.122)]:
            r+=rise
            w=.014 if z<.9 else .011
            c=PIVOT+[0,0,z]
            s.lathe(HIDE,[(-w-.002,r),(-w,r+.009),(w,r+.009),(w+.002,r)],
                    j,24,WINE if red else TEAL,c,FORWARD,(1.4,3.))
            for d in [-w,w]:
                s.ring(CORD,c+[0,0,d],r+.008,r+.008,.0036,j,24,5,.91,FORWARD)
        # Folded welts on opposite sides, with criss-crossed saddle stitches.
        for side in [-1,1]:
            for zi,zf in [(.188,.354),(.447,.645),(.751,.918)]:
                u=np.linspace(zi,zf,7)
                rr=np.interp(u,rows[:,0],rows[:,1])+rise
                for e in [-1,1]:
                    edge=PIVOT+vec(side*(rr+.0008),np.full_like(u,e*.010),u)
                    s.sweep(CLOTH,edge,.0042,j,WINE if red else TAN,n=5)
                for k in range(6):
                    path=[PIVOT+[side*(rr[k]+.003),-.011,u[k]],
                          PIVOT+[side*(rr[k]+.006),0,u[k]+.005],
                          PIVOT+[side*(rr[k]+.003),.011,u[k]+.011]]
                    s.sweep(CORD,path,.0025,j,.88,n=4)
    cover(b,False)
    cover('drill_sleeve',True)
    # End lacing curls into a recessed leather rosette. The only furthest
    # points are the linen crown itself, exactly 2.55 m from the spindle.
    for a in np.arange(8)*tau/8:
        points=[]
        for z,r in rows[20:-1]:
            points.append(PIVOT+[(r+.0015)*sin(a),-(r+.0015)*cos(a),min(z,1.045)])
        s.sweep(CLOTH,points,.0031,b,TAN,n=5)
    s.ring(CORD,PIVOT+[0,0,1.035],.06,.06,.0038,b,22,5,.89,FORWARD)

def add(s):
    rig(s)
    bearing(s)
    spar(s)
    bolster(s)
    animate(s)
