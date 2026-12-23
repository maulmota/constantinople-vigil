"""Control curves for the Keeper. Distances in metres and cues in sixtieths."""
from bones import *
from types import SimpleNamespace
from studio import pulse

@lru_cache(None)
def fit(rows):
    return PchipInterpolator([r[0] for r in rows],[r[1:] for r in rows])

def path(n,*rows):
    return fit(tuple(rows))(min(max(n,rows[0][0]),rows[-1][0]))

def key(n,*rows):
    return float(path(n,*rows)[0])

def slerp(a,b,w):
    if w<=0:return a
    if w>=1:return b
    return a@Rotation.from_rotvec(Rotation.from_matrix(a.T@b).as_rotvec()*w).as_matrix()

def aim(n,*rows):
    if n<=rows[0][0]:return rows[0][1]
    for (a,m),(b,q) in zip(rows,rows[1:]):
        if n<=b:return slerp(m,q,easy((n-a)/(b-a)))
    return rows[-1][1]

def curb(x,a,b):return easy((x-a)/(b-a))
def on(n,a,b,c,d):return curb(n,a,b)-curb(n,c,d)
def pos(t,p):return (t,*p)
def curl(p,n,amplitude):
    p.flex+=amplitude*sin(tau*n)


def origin():
    return SimpleNamespace(hip=HIP,hem=BASE_HEM,chest=CENTER,throat=HEAD-CENTER,
             spine=I,pelvis=I,skirt=I,look=rot(15,6,-5.7),
             glove=POSES['stoop'][0],tool=POSES['stoop'][1],bearing=0.,
             left=v(.802,1.61,1.013),palm=rot(65,16,8),brace=0.,flex=.61,
             eye=O,hook=0.,raiseArm=0.,arms=[v(-1,-.166,-.625),v(1,-.166,-.625)],
             step=[O,O],sole=[I,I],fray=0.,yaw=0.,closing=0.,crush=0.,
             hips=I)

def breathe(p,n):
    # Four seconds. The chin follows the shoulders a few ticks later.
    t=n*tau/240
    p.chest=CENTER+v(.034*sin(t),.036*sin(t+.24)-.00856,.039*sin(t-.29)+.01115)
    p.hip=HIP+v(.024*sin(t),.011*sin(t),-.019*sin(t))
    p.spine=rot(1.9*sin(t-.4),3.25*sin(t),1.64*sin(t+.16))
    p.look=rot(15+3.8*sin(t-.71),6+10*sin(t-.22)+2*sin(2*t),-5.7+3.*sin(t))
    p.eye=v(.004*sin(t+.4),.004*sin(2*t),.001)
    p.glove=p.glove+v(.03*sin(t),.042*sin(t+.11),.024*sin(t))
    p.tool=p.tool@rot(1.66*sin(t-.8),3.44*sin(t),-1.29*sin(t+.12))
    p.left=p.left+v(.043*sin(t),.048*sin(t-.37),-.035*sin(t+.18))
    p.palm=p.palm@rx(7*sin(t+.42))
    p.fray=3.5*sin(t-.73)
    curl(p,n/240,.076)

def cycle(p,n,back=False):
    speed=(RETREAT if back else WALK)/60
    length,plant,lift=(48,24,.197) if back else (60,32,.205)
    sign=-1 if back else 1
    for i in range(2):
        h=(n+i*length/2)%length
        q=max(0,(h-plant)/(length-plant))
        z=(plant*.5-h+length*easy(q))*speed*sign
        y=lift*sin(q*pi)**2
        p.sole[i]=rx(24*sign*sin(q*pi)**2*cos(q*pi))
        p.step[i]=v((-1 if i==0 else 1)*.039*sin(q*pi)**2,y,z)
    return tau*n/length

def stride(p,n):
    t=cycle(p,n)
    d=sin(t-.18)
    a=cos(t)
    b=.5-.5*cos(2*t)
    p.hip=HIP+v(-.065*d,-.083+.081*b,-.005)
    p.pelvis=ry(5.5*a)
    p.hips=p.pelvis
    p.chest=CENTER+v(-.113*d,-.121+.122*b,.107+.058*a)
    p.spine=rot(7-2.4*b,-9*a,4.6*d)
    p.look=rot(20-5*b,3.2*a,-6+5.8*d)
    p.hem=BASE_HEM+v(-.022*d,.038+.021*b,-.101+.018*sin(2*t))
    p.skirt=ry(2.65*cos(t+.08))
    p.glove=p.glove+v(-.099+.034*d-.159*max(0.,cos(t-.85))**2,-.021+.094*b,-.039-.24*a)
    p.tool=p.tool@rot(-5.-6*cos(t-.5),5*sin(t),3.1*d)
    p.left=p.left+v(-.064*d,.063*b,.06+.274*a)
    p.palm=p.palm@rot(15*a,-9*d,-8.1*a)
    p.fray=11*sin(t-.19)
    curl(p,n/60,.086)

def radial(p,n,tamp):
    start,stop,end=(78,85,162) if tamp else (72,93,166)
    contact,orient=POSES['tamp' if tamp else 'sweep']
    a,b=(35,112) if tamp else (35,119)
    b2=end-25
    brace=on(n,0,42,b,end)
    p.brace=on(n,11,a,b,b2)
    p.flex=.61*(1-on(n,24,a,b,b+11))
    p.left=path(n,pos(0,p.left),(11,.623,1.649,1.081),(28,.121,1.501,.881),
               (b,.121,1.501,.881),(b+12,.369,1.591,1.15),pos(end,p.left))
    p.palm=aim(n,(0,p.palm),(29,rx(43)),(b,rx(49)),(end,p.palm))
    # The first hand gathers the tool forward before turning. Both palms
    # then follow the same pivot. The counterweight runs beside the folds.
    if tamp:
        # A poised high bell held above the deltoids. Arrest it on the stone.
        p.glove=path(n,pos(0,p.glove),(14,-.845,1.79,1.045),(35,-.414,2.03,1.137),
                   (52,-.414,2.493,1.06),(64,-.385,2.615,1.107),pos(start,contact),
                   pos(stop,contact),(99,-.317,1.804,.91),(117,-.392,1.785,.997),
                   (140,-.853,1.614,.991),pos(end,p.glove))
        p.tool=aim(n,(0,p.tool),(18,rot(47,-8,9)),(38,rx(49)),(61,rx(34)),
                   (start,orient),(stop,orient),(102,rx(83)),(120,rx(58)),(end,p.tool))
        up=on(n,27,60,64,78)
        p.look=rot(15+11*brace-31*up,6*(1-brace),-5.7+7*brace-5*up)
        p.chest=mix(CENTER,v(.245,2.345,-.400),brace)+v(-.078,.554,.143)*up
        p.hip=mix(HIP,v(.341,1.34,-.489),brace)+v(-.112,.135,.124)*up
        p.hook=up
    else:
        p.glove=path(n,pos(0,p.glove),(14,-.827,1.761,1.007),(35,-.384,1.699,1.015),
                    (57,-.303,1.544,.85),pos(start,contact),pos(stop,contact),
                    (103,-.309,1.262,.849),(122,-.393,1.78,.965),(144,-.861,1.589,1.012),pos(end,p.glove))
        p.tool=aim(n,(0,p.tool),(18,rot(51,-8,9)),(35,rx(67)),(58,rx(82)),
                   (start,orient),(stop,orient),(110,rx(89)),(125,rx(53)),(end,p.tool))
        # Match both the position and the angular speed at the seams.
        if n<=64:p.bearing=key(n,(0,0),(15,-4),(51,-91),(64,-99.42857142857))
        elif n<72:p.bearing=-99.42857142857+(n-64)**2*SWEEP/168
        elif n<=93:p.bearing=-72+(n-72)*144/21
        elif n<101:p.bearing=99.42857142857-(101-n)**2*SWEEP/168
        else:p.bearing=key(n,(101,99.42857142857),(122,68),(142,15),(end,0))
        p.chest=mix(CENTER,v(.245,2.345,-.400),brace)
        p.hip=mix(HIP,v(.341,1.34,-.489),brace)
        p.look=rot(15+8*brace,6*(1-brace)-.61*p.bearing,-5.7+9*brace)
    p.hem=mix(BASE_HEM,v(.018,.246,-.105),brace)
    p.fray=4*brace-7*sin(radians(p.bearing))
    p.arms[1]=mix(p.arms[1],v(.82,-.60,-.64),brace)
    p.eye=v(.005*brace,.002*p.hook-.006*brace,0)
    # The planted feet hold their original world marks throughout the turn.
    p.yaw=p.bearing

def pour(p,n):
    mark,turn=POSES['oil']
    x=on(n,0,62,119,193)
    y=on(n,6,44,53,84)
    p.glove=path(n,pos(0,p.glove),(23,-1.085,1.46,.738),(47,-1.30,2.195,.899),
               (69,-1.166,1.715,.735),pos(84,mark),pos(108,mark),
               (131,-1.094,1.45,.507),(156,-.978,1.656,.593),pos(193,p.glove))
    p.tool=aim(n,(0,p.tool),(39,rot(21,8,31)),(67,rot(9,5,17)),(84,turn),
               (108,turn),(141,rot(18,3,11)),(193,p.tool))
    tap=sum(pulse(n,h,5,7) for h in (84,96,108))
    p.chest=CENTER+v(.17,-.222,-.127)*x+v(-.035,.35,.105)*y+Y*(.045*tap)
    p.hip=HIP+v(.083,-.105,-.074)*x
    p.spine=rot(3*x,-9*x,6.5*x+2*tap)
    p.look=rot(15-28*y+3*tap,6-31*x,-5.7-11*x+8*tap)
    p.left=p.left+v(-.461,.463,.151)*x+v(.061,.055,.069)*tap
    p.palm=p.palm@rot(-39*x,33*x,-15*x+8*tap)
    p.flex=.61+.19*x-.32*tap
    p.fray=-5*x+6*tap
    p.eye=v(-.006*x,.005*y,.001)

def reach(p,n):
    # A single hand takes the 3.56 m snuffer all the way up. The other
    # keeps balance. Its fingers close only as the lost name comes down.
    u=on(n,32,104,115,143)
    dip=on(n,0,26,30,63)
    tilt=on(n,19,104,115,138)
    p.glove=path(n,pos(0,p.glove),(26,-1.133,1.38,.825),(55,-1.268,2.202,.859),
        (80,-.936,3.287,.729),pos(108,GRIP),pos(115,GRIP),
        (126,-.816,3.401,.838),(140,-1.124,2.163,.791),(158,-1.09,1.731,.539),
        (188,-.987,1.538,.502),(228,-.957,1.535,.556))
    p.tool=aim(n,(0,p.tool),(27,rot(38,-4,18)),(53,rot(31,3,16)),(84,rot(22,0,-3)),
       (108,MOUNT),(115,MOUNT),(132,rot(22,2,7)),(169,rot(5,8,3)),(228,rot(5,5,4)))
    p.hem=BASE_HEM+v(.032,.052,.051)*u
    p.hip=HIP+v(-.008,.049,.071)*u+v(.081,-.213,-.154)*dip
    p.chest=CENTER+v(-.031,-.261,.034)*dip+v(0,.54575775,-.181)*u
    p.throat=mix(HEAD-CENTER,v(.068,.271,.411),tilt)
    p.spine=rot(2*dip,-7*dip,-3*dip)
    p.raiseArm=u
    p.look=rot(key(n,(0,15),(25,20),(68,-27),(108,-38),(121,-38),(170,-17),(181,-20),(228,21)),
               6-20*tilt-6*curb(n,115,167),-5.7+10*tilt)
    p.eye=v(-.003*tilt,.009*tilt-.005*curb(n,181,228),.002*tilt)
    p.left=p.left+v(.068,.358,-.497)*u+v(-.16,-.114,.063)*dip
    p.palm=p.palm@rot(12*u,17*u,-41*u)
    p.flex=.61+.35*u
    p.arms[0]=mix(p.arms[0],v(-1,-.77,-.47),on(n,21,77,139,162))
    p.step[0]=v(0,.153*sin(pi*curb(n,23,64))**2,-.575*curb(n,23,64))
    p.step[1]=v(0,.137*sin(pi*curb(n,75,106))**2,.575*curb(n,75,106))
    retreat=curb(n,115,149)
    if n>=132:
        t=cycle(p,n-132,True)
        w=on(n,132,143,211,228)
        h=.5-.5*cos(2*t)
        p.chest=p.chest+v(-.084*sin(t),-.061+.091*h,-.021+.053*cos(t))*w
        p.hip=p.hip+v(-.063*sin(t),-.058+.074*h,.029*cos(t))*w
        p.spine=p.spine@rot(3*h*w,-7*cos(t)*w,4*sin(t)*w)
        p.glove=p.glove+w*v(.037*sin(t),.097*h,.177*cos(t))
        p.tool=p.tool@rx(-2.8*w*sin(t))
        p.left=p.left+w*v(-.08*sin(t),.085*h,-.233*cos(t))
        p.fray=12*sin(t-.3)*w
    p.hem=p.hem+v(0,.066,.041)*retreat
    p.left=p.left+v(-.086,.060,-.034)*retreat
    p.spine=p.spine@ry(7*retreat*on(n,112,145,206,228))
    p.look=p.look@ry(3.9*sin(pi*retreat))

def watching(p,n):
    reach(p,228)
    t=tau*n/120
    p.chest=p.chest+v(.031*sin(t),-.045*sin(t)**2,.066*sin(t))
    p.spine=p.spine@rot(3*sin(t),1.6*sin(t),-3.25*sin(t))
    p.look=rot(21+5*sin(t)+1.5*sin(2*t),2*sin(t),-5.7+5*sin(t))
    p.eye=p.eye+v(.006*sin(t),-.004*sin(t),0)
    p.left=p.left+v(-.051*sin(t),.131*sin(t)**2,.061*sin(t))
    p.palm=p.palm@ry(17*sin(t))
    p.glove=p.glove+v(.012*sin(t),-.036*sin(t),.016*sin(t))
    p.tool=p.tool@rot(1.8*sin(t),3*sin(t),-1.8*sin(t))
    curl(p,n/120,.106)
